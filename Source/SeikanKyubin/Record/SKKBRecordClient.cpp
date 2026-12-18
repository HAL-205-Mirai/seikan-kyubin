#include "Record/SKKBRecordClient.h"

#include "Algo/Count.h"
#include "Record/SKKBRecordCodes.h"
#include "Record/SKKBRecordProtocol.h"

FSKKBRecordClient::FSKKBRecordClient(const FConfig& InConfig, TSharedRef<ISKKBRecordTransport> InTransport, FClock InClock,
	FSKKBRecordFileOps RecordFileOps)
	: Config(InConfig), Transport(MoveTemp(InTransport)), Clock(MoveTemp(InClock))
{
	if (!Clock.NowSeconds)
	{
		Clock.NowSeconds = []() { return FPlatformTime::Seconds(); };
	}
	if (!Clock.UtcNow)
	{
		Clock.UtcNow = []() { return FDateTime::UtcNow(); };
	}
	if (!Config.QueueRoot.IsEmpty())
	{
		RecordRandom.Initialize(FPlatformTime::Cycles() ^ GetTypeHash(FGuid::NewGuid()));
		RecordQueue = MakeUnique<FSKKBRecordQueue>(Config.QueueRoot, Config.Endpoint.Environment, MoveTemp(RecordFileOps));
		// Reserve codes even from files that recovery is about to retire.
		bRecordHistoryReady = RecordQueue->LoadIssuedCodes(RecordIssued);
		RecordPending = RecordQueue->LoadPending();
		for (auto& RecordPlay : RecordPending)
		{
			if (RecordPlay.State == ESKKBPlayState::Submitting)
			{
				IssueCode(RecordPlay);
			}
		}
	}
}

FSKKBRecordClient::~FSKKBRecordClient()
{
	TArray<int32> RecordHandles;
	InFlight.GetKeys(RecordHandles);
	InFlight.Reset();
	for (int32 RecordHandle : RecordHandles)
	{
		Transport->Cancel(RecordHandle);
	}
}

FSKKBHttpRequest FSKKBRecordClient::MakeRequest(const TCHAR* Verb, const FString& Path, float TimeoutS) const
{
	FSKKBHttpRequest RecordRequest;
	RecordRequest.Verb = Verb;
	RecordRequest.Url = Config.Endpoint.BaseUrl + Path;
	RecordRequest.TimeoutS = TimeoutS;
	RecordRequest.Headers.Add(TEXT("CF-Access-Client-Id"), Config.Secrets.ClientId);
	RecordRequest.Headers.Add(TEXT("CF-Access-Client-Secret"), Config.Secrets.ClientSecret);
	RecordRequest.Headers.Add(TEXT("Accept"), TEXT("application/json"));
	return RecordRequest;
}

int32 FSKKBRecordClient::Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone)
{
	// Each attempt owns a separate callback. A stale completion cannot consume a newer attempt,
	// even if the transport reuses handles. Send never completes inline.
	const auto RecordCallback = MakeShared<FRecordCallback>();
	RecordCallback->OnDone = MoveTemp(OnDone);
	const TWeakPtr<FRecordCallback> RecordWeak = RecordCallback;
	RecordCallback->Handle = Transport->Send(Request, [this, RecordWeak](const FSKKBHttpResult& RecordResult)
	{
		const auto RecordLive = RecordWeak.Pin();
		if (RecordLive && InFlight.Remove(RecordLive->Handle))
		{
			RecordLive->OnDone(RecordResult);
		}
	});
	InFlight.Add(RecordCallback->Handle, RecordCallback);
	return RecordCallback->Handle;
}

void FSKKBRecordClient::Cancel(int32 Handle)
{
	if (InFlight.Remove(Handle))
	{
		Transport->Cancel(Handle);
	}
}

void FSKKBRecordClient::ClearLastRecord()
{
	++DisplayGeneration;
	LastRecord = {};
}

void FSKKBRecordClient::BeginPending()
{
	ClearLastRecord();
	LastRecord.Status = ESKKBPlayRecordStatus::Pending;
}

void FSKKBRecordClient::Submit(int32 Score, int32 MaxCombo, int32 DurationS)
{
	if (Score < 0 || MaxCombo < 0 || !FSKKBPlayData::IsValidDuration(DurationS))
	{
		// The shared boundary used by Blueprint, the console path and the round hook: refuse before a UUID,
		// a queue write or a POST can happen.
		BeginPending();
		LastRecord.Score = Score;
		LastRecord.MaxCombo = MaxCombo;
		if (!FSKKBPlayData::IsValidDuration(DurationS))
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Rejecting invalid duration_s=%d"), DurationS);
		}
		else
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Rejecting negative score=%d max_combo=%d"), Score, MaxCombo);
		}
		FRecordSubmit RecordRejected;
		RecordRejected.Generation = DisplayGeneration;
		RecordRejected.Play.Score = Score;
		RecordRejected.Play.MaxCombo = MaxCombo;
		FSKKBPlayRecord RecordFailed;
		RecordFailed.Status = ESKKBPlayRecordStatus::Failed;
		Publish(RecordRejected, MoveTemp(RecordFailed));
		return;
	}

	const double RecordNow = Clock.NowSeconds();
	BeginPending();
	LastRecord.Score = Score;
	LastRecord.MaxCombo = MaxCombo;
	CancelUpload();
	if (ActiveSubmit)
	{
		FallBack();
	}

	auto& RecordSubmit = ActiveSubmit.Emplace();
	RecordSubmit.Generation = DisplayGeneration;
	RecordSubmit.Deadline = RecordNow + Config.SubmitDeadlineS;
	RecordSubmit.Play.RequestId = SKKBRecordProtocol::NewRequestId();
	RecordSubmit.Play.Environment = Config.Endpoint.Environment;
	RecordSubmit.Play.Score = Score;
	RecordSubmit.Play.MaxCombo = MaxCombo;
	RecordSubmit.Play.DurationS = DurationS;
	RecordSubmit.Play.PlayedAtUtc = RecordSubmit.Play.CreatedUtc = Clock.UtcNow();
	if (RecordQueue && !RecordQueue->SavePending(RecordSubmit.Play))
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot save submitting request_id=%s"), *RecordSubmit.Play.RequestId);
	}

	if (bForceOffline || (RecordQueue && bWriteBlocked) || OnlineState == ESKKBOnlineState::Offline
		|| OnlineState == ESKKBOnlineState::Misconfigured)
	{
		FallBack();
		return;
	}
	SendSubmit(Clock.NowSeconds());
}

void FSKKBRecordClient::SendSubmit(double Now)
{
	auto& RecordSubmit = ActiveSubmit.GetValue();
	if (Now >= RecordSubmit.Deadline)
	{
		FallBack(ESKKBOnlineState::Offline);
		return;
	}
	const float RecordTimeout = FMath::Min(Config.SubmitAttemptTimeoutS, static_cast<float>(RecordSubmit.Deadline - Now));
	RecordSubmit.Handle = PostScore(RecordSubmit.Play, RecordTimeout,
		[this](const FSKKBHttpResult& RecordResult) { OnSubmitResult(RecordResult); });
}

int32 FSKKBRecordClient::PostScore(const FSKKBPlayData& RecordPlay, float RecordTimeout,
	TFunction<void(const FSKKBHttpResult&)> RecordDone)
{
	auto RecordRequest = MakeRequest(TEXT("POST"), TEXT("/api/scores"), RecordTimeout);
	RecordRequest.Headers.Add(TEXT("Content-Type"), TEXT("application/json"));
	RecordRequest.Body = SKKBRecordProtocol::ScoreBody(RecordPlay);
	return Send(RecordRequest, MoveTemp(RecordDone));
}

void FSKKBRecordClient::Tick()
{
	const double RecordNow = Clock.NowSeconds();
	if (ActiveSubmit)
	{
		if (RecordNow >= ActiveSubmit->Deadline)
		{
			FallBack(ESKKBOnlineState::Offline);
		}
		else if (!ActiveSubmit->Handle && RecordNow >= ActiveSubmit->RetryAt)
		{
			SendSubmit(RecordNow);
		}
	}
	TickProbe(RecordNow);
}

void FSKKBRecordClient::TickProbe(double Now)
{
	if (Config.ProbeIntervalS <= 0.f || bForceOffline || ProbeHandle != 0)
	{
		return;
	}
	if (!LastProbeSentAt || Now >= *LastProbeSentAt + Config.ProbeIntervalS)
	{
		SendProbe(Now);
	}
}

void FSKKBRecordClient::SendProbe(double Now)
{
	LastProbeSentAt = Now;
	ProbeHandle = Send(MakeRequest(TEXT("GET"), TEXT("/api/rankings?count=1"), Config.ProbeTimeoutS),
		[this](const FSKKBHttpResult& Result) { OnProbeResult(Result); });
}

void FSKKBRecordClient::OnProbeResult(const FSKKBHttpResult& Result)
{
	using namespace SKKBRecordProtocol;
	ProbeHandle = 0;
	if (bForceOffline)
	{
		return;
	}
	const auto RecordKind = Classify(Result);
	if (RecordKind == ESKKBResponseKind::Success)
	{
		TArray<FSKKBRankingEntry> RecordEntries;
		if (ParseRankings(Result.Body, RecordEntries))
		{
			if (const auto RecordSkew = ClockSkewSeconds(Result.DateHeader, Clock.UtcNow()))
			{
				ClockSkew = *RecordSkew;
				RecordProbeSkew(*RecordSkew);
			}
			// With no uploadable play available for a trial, let the next foreground POST test writes.
			if (RecordQueue && bWriteBlocked && GetUploadableCount() == 0)
			{
				bWriteBlocked = false;
			}
			SetOnlineState(bWriteBlocked ? ESKKBOnlineState::Misconfigured : ESKKBOnlineState::Online);
			TryStartUpload(bWriteBlocked);
			return;
		}
		SetOnlineState(ESKKBOnlineState::Offline);
		return;
	}
	if (RecordKind == ESKKBResponseKind::ConfigError)
	{
		LogConfigError(TEXT("probe"), Result);
		SetOnlineState(ESKKBOnlineState::Misconfigured);
		return;
	}
	if (RecordKind == ESKKBResponseKind::Rejected || RecordKind == ESKKBResponseKind::NotFound)
	{
		SetOnlineState(ESKKBOnlineState::Misconfigured);
		return;
	}
	SetOnlineState(ESKKBOnlineState::Offline);
}

void FSKKBRecordClient::RecordProbeSkew(double Skew)
{
	if (FMath::Abs(Skew) <= 60.0)
	{
		return;
	}
	if (LastClockWarningSkew && FMath::Abs(Skew - *LastClockWarningSkew) < 30.0)
	{
		return;
	}
	LastClockWarningSkew = Skew;
	const int64 RecordWholeSeconds = FMath::RoundToInt64(FMath::Abs(Skew));
	UE_LOG(LogSKKBRecord, Warning, TEXT("Clock is %lld s %s the server"), RecordWholeSeconds,
		Skew >= 0.0 ? TEXT("ahead of") : TEXT("behind"));
}

void FSKKBRecordClient::OnSubmitResult(const FSKKBHttpResult& Result)
{
	using namespace SKKBRecordProtocol;
	ActiveSubmit->Handle = 0;

	// A parsed success or a definitive rejection is handled even at the deadline. A success means the server
	// already holds the record, and falling back would publish a venue code that supersedes it; a rejection
	// must be archived rather than queued for another upload. Only the other outcomes consult the deadline.
	const auto RecordKind = Classify(Result);
	FSKKBScoreResponse RecordScore;
	if (RecordKind == ESKKBResponseKind::Success && ParseScoreResponse(Result.Body, RecordScore))
	{
		auto RecordFinished = TakeSubmit();
		FinishSuccess(RecordFinished.Play, RecordScore.PlayerId);
		FSKKBPlayRecord RecordValue;
		RecordValue.Status = ESKKBPlayRecordStatus::Online;
		RecordValue.PlayCode = RecordScore.PlayerId;
		RecordValue.Rank = RecordScore.Rank;
		RecordValue.Total = RecordScore.Total;
		RecordValue.CardUrl = CardUrl(Config.Endpoint.CardUrlTemplate, RecordValue.PlayCode);
		bWriteBlocked = false;
		SetOnlineState(ESKKBOnlineState::Online);
		Publish(RecordFinished, MoveTemp(RecordValue));
		TryStartUpload(false);
		return;
	}
	if (RecordKind == ESKKBResponseKind::Rejected)
	{
		const auto RecordFinished = TakeSubmit();
		DropRejected(RecordFinished.Play, SafeLogText(ServerError(Result.Body)));
		FSKKBPlayRecord RecordFailed;
		RecordFailed.Status = ESKKBPlayRecordStatus::Failed;
		Publish(RecordFinished, MoveTemp(RecordFailed));
		return;
	}

	const double RecordNow = Clock.NowSeconds();
	if (RecordNow >= ActiveSubmit->Deadline)
	{
		FallBack(ESKKBOnlineState::Offline);
		return;
	}
	if (RecordKind == ESKKBResponseKind::ConfigError || RecordKind == ESKKBResponseKind::NotFound)
	{
		bWriteBlocked = true;
		LogConfigError(TEXT("submit"), Result);
		FallBack(ESKKBOnlineState::Misconfigured);
		return;
	}

	// Includes a 2xx response whose body was not a score.
	const double RecordRetryAt = RecordNow + Config.SubmitRetryDelayS;
	if (ActiveSubmit->Retries < Config.SubmitRetries && RecordRetryAt < ActiveSubmit->Deadline)
	{
		++ActiveSubmit->Retries;
		ActiveSubmit->RetryAt = RecordRetryAt;
		return;
	}
	FallBack(ESKKBOnlineState::Offline);
}

FSKKBRecordClient::FRecordSubmit FSKKBRecordClient::TakeSubmit()
{
	// Detach before any state listener can submit another play.
	auto RecordFinished = MoveTemp(ActiveSubmit.GetValue());
	ActiveSubmit.Reset();
	Cancel(RecordFinished.Handle);
	return RecordFinished;
}

void FSKKBRecordClient::FallBack(TOptional<ESKKBOnlineState> NewState)
{
	const auto RecordFinished = TakeSubmit();
	FSKKBPlayRecord RecordOffline;
	RecordOffline.Status = ESKKBPlayRecordStatus::Offline;
	if (RecordQueue)
	{
		auto& RecordPlay = RecordPending.Add_GetRef(RecordFinished.Play);
		if (IssueCode(RecordPlay))
		{
			RecordOffline.PlayCode = RecordPlay.PlayerId;
			RecordOffline.CardUrl = SKKBRecordProtocol::CardUrl(Config.Endpoint.CardUrlTemplate, RecordPlay.PlayerId);
		}
		else
		{
			RecordOffline.Status = ESKKBPlayRecordStatus::Failed;
		}
	}
	if (NewState)
	{
		SetOnlineState(*NewState);
	}
	Publish(RecordFinished, MoveTemp(RecordOffline));
}

bool FSKKBRecordClient::IssueCode(FSKKBPlayData& RecordPlay)
{
	if (!bRecordHistoryReady)
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot issue venue code without history request_id=%s"), *RecordPlay.RequestId);
		return false;
	}
	RecordPlay.PlayerId = SKKBRecordCodes::IssueVenueCode(Config.MachinePrefix, RecordIssued, RecordRandom, Config.VenueCodeMaxTries);
	if (RecordPlay.PlayerId.IsEmpty())
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot issue venue code request_id=%s"), *RecordPlay.RequestId);
		return false;
	}
	RecordIssued.Add(RecordPlay.PlayerId);
	if (!RecordQueue->AppendIssuedCode(RecordPlay.PlayerId))
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot append issued code request_id=%s code=%s"),
			*RecordPlay.RequestId, *RecordPlay.PlayerId);
		// The play's file is the only other copy of the code until the history is repaired.
		RecordUnappendedCodes.Add(RecordPlay.PlayerId);
	}
	RecordPlay.State = ESKKBPlayState::Queued;
	if (!RecordQueue->SavePending(RecordPlay))
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("request_id=%s code=%s not saved; may be lost if the game closes before the upload"),
			*RecordPlay.RequestId, *RecordPlay.PlayerId);
	}
	return true;
}

void FSKKBRecordClient::FinishSuccess(FSKKBPlayData& RecordPlay, const FString& RecordCode)
{
	if (!RecordQueue) return;

	// A code whose history append failed is protected only by this play's pending file. Repair the history before
	// that last copy is retired, whether by removal or by the done marker.
	if (RecordUnappendedCodes.Remove(RecordPlay.PlayerId) > 0
		&& !RecordQueue->AppendIssuedCode(RecordPlay.PlayerId))
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot repair issued code request_id=%s code=%s"),
			*RecordPlay.RequestId, *RecordPlay.PlayerId);
	}
	FSKKBPlayData RecordDone = RecordPlay;
	RecordDone.State = ESKKBPlayState::Done;
	RecordDone.PlayerId = RecordCode;
	if (RecordQueue->RetireAcknowledged(RecordDone) == ESKKBRetireResult::AtRisk)
	{
		UE_LOG(LogSKKBRecord, Error,
			TEXT("request_id=%s retirement could not be verified; the play may upload again after restart"),
			*RecordPlay.RequestId);
	}
}

void FSKKBRecordClient::DropRejected(const FSKKBPlayData& RecordPlay, const FString& RecordError)
{
	const bool bRecordFailed = RecordQueue && !RecordQueue->MoveToDropped(RecordPlay, RecordError);
	// A foreground play has no venue code; leave the field out instead of printing an empty code=.
	const FString RecordCodeText = RecordPlay.PlayerId.IsEmpty()
		? FString()
		: FString::Printf(TEXT(" code=%s"), *RecordPlay.PlayerId);
	UE_LOG(LogSKKBRecord, Error, TEXT("%s rejected request_id=%s%s error=%s%s"),
		RecordPlay.State == ESKKBPlayState::Queued ? TEXT("Upload") : TEXT("Score"),
		*RecordPlay.RequestId, *RecordCodeText, *RecordError, bRecordFailed ? TEXT(" (could not save dropped)") : TEXT(""));
}

bool FSKKBRecordClient::IsUploadable(const FSKKBPlayData& RecordPlay) const
{
	// A mismatched success keeps the play for reconciliation but skips it for the rest of this run.
	return RecordPlay.State == ESKKBPlayState::Queued && !RecordSkippedUploads.Contains(RecordPlay.RequestId);
}

int32 FSKKBRecordClient::GetUploadableCount() const
{
	return static_cast<int32>(Algo::CountIf(RecordPending,
		[this](const FSKKBPlayData& RecordPlay) { return IsUploadable(RecordPlay); }));
}

int32 FSKKBRecordClient::GetQueuedCount() const
{
	return static_cast<int32>(Algo::CountIf(RecordPending, [](const FSKKBPlayData& RecordPlay)
	{
		return RecordPlay.State == ESKKBPlayState::Queued;
	}));
}

void FSKKBRecordClient::Flush()
{
	TryStartUpload(bWriteBlocked);
}

void FSKKBRecordClient::CancelUpload()
{
	if (RecordUploadHandle)
	{
		Cancel(RecordUploadHandle);
		RecordUploadHandle = 0;
	}
}

void FSKKBRecordClient::TryStartUpload(bool bTrialOnly)
{
	if (bForceOffline || RecordUploadHandle || ActiveSubmit || (bWriteBlocked && !bTrialOnly))
	{
		return;
	}

	int32 RecordOldest = INDEX_NONE;
	for (int32 RecordIndex = 0; RecordIndex < RecordPending.Num(); ++RecordIndex)
	{
		const auto& RecordPlay = RecordPending[RecordIndex];
		if (!IsUploadable(RecordPlay))
		{
			continue;
		}
		if (RecordOldest == INDEX_NONE || RecordPlay.CreatedUtc < RecordPending[RecordOldest].CreatedUtc
			|| (RecordPlay.CreatedUtc == RecordPending[RecordOldest].CreatedUtc
				&& RecordPlay.RequestId.Compare(RecordPending[RecordOldest].RequestId, ESearchCase::CaseSensitive) < 0))
		{
			RecordOldest = RecordIndex;
		}
	}
	if (RecordOldest != INDEX_NONE)
	{
		// No entry is removed or reordered while an upload is in flight: only this completion removes one, and a
		// foreground submit cancels the callback first. The request id is still looked up on completion so a future
		// removal path cannot make the index stale.
		const FString RecordUploadId = RecordPending[RecordOldest].RequestId;
		RecordUploadHandle = PostScore(RecordPending[RecordOldest], Config.SubmitAttemptTimeoutS,
			[this, RecordUploadId](const FSKKBHttpResult& RecordResult) { OnUploadResult(RecordUploadId, RecordResult); });
	}
}

void FSKKBRecordClient::OnUploadResult(const FString& RecordRequestId, const FSKKBHttpResult& RecordResult)
{
	using namespace SKKBRecordProtocol;
	RecordUploadHandle = 0;
	const int32 RecordIndex = RecordPending.IndexOfByPredicate(
		[&RecordRequestId](const FSKKBPlayData& RecordPlay) { return RecordPlay.RequestId == RecordRequestId; });
	if (RecordIndex == INDEX_NONE)
	{
		return;
	}
	auto& RecordPlay = RecordPending[RecordIndex];
	auto RecordKind = Classify(RecordResult);
	FSKKBScoreResponse RecordScore;
	if (RecordPlay.Attempts < MAX_int32)
	{
		++RecordPlay.Attempts;
	}
	RecordPlay.LastError = FString::Printf(TEXT("HTTP %d"), RecordResult.Status);
	bool bRecordMismatch = false;
	if (RecordKind == ESKKBResponseKind::Success)
	{
		if (!ParseScoreResponse(RecordResult.Body, RecordScore))
		{
			RecordPlay.LastError = TEXT("Invalid score response");
			RecordKind = ESKKBResponseKind::Transient;
		}
		else if (!RecordScore.PlayerId.Equals(RecordPlay.PlayerId, ESearchCase::CaseSensitive))
		{
			// A valid 2xx whose code differs reached the application: keep the entry for reconciliation but do not
			// let it block the queue. The returned code is recorded for the operator.
			RecordPlay.LastError = FString::Printf(TEXT("Upload player_id mismatch expected=%s returned=%s"),
				*RecordPlay.PlayerId, *RecordScore.PlayerId);
			UE_LOG(LogSKKBRecord, Warning,
				TEXT("Upload player_id mismatch request_id=%s expected=%s returned=%s"),
				*RecordPlay.RequestId, *RecordPlay.PlayerId, *RecordScore.PlayerId);
			bRecordMismatch = true;
		}
		else
		{
			RecordPlay.LastError.Reset();
		}
	}
	else if (RecordKind == ESKKBResponseKind::Rejected)
	{
		RecordPlay.LastError = SafeLogText(ServerError(RecordResult.Body));
	}
	else if (RecordResult.bTimedOut || !RecordResult.bConnected)
	{
		RecordPlay.LastError = RecordResult.bTimedOut ? TEXT("Timeout") : TEXT("No connection");
	}

	// Only a play that stays queued records its attempt. A success or a rejection retires the file, so saving
	// there would be pointless work and a file lock on it could only produce a misleading warning. A mismatched
	// success keeps its file, so it records the attempt too.
	const bool bRecordKept = bRecordMismatch
		|| (RecordKind != ESKKBResponseKind::Success && RecordKind != ESKKBResponseKind::Rejected);
	if (bRecordKept && !RecordQueue->SavePending(RecordPlay))
	{
		UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot save upload attempt operation=SavePending request_id=%s"),
			*RecordPlay.RequestId);
	}

	if (bRecordMismatch)
	{
		// The POST reached the application, so the write route works. Keep the entry on disk for reconciliation
		// but skip it for the rest of this run so one bad reply cannot block the queue; the next launch retries it.
		RecordSkippedUploads.Add(RecordPlay.RequestId);
		bWriteBlocked = false;
		SetOnlineState(ESKKBOnlineState::Online);
		TryStartUpload(false);
		return;
	}

	if (RecordKind == ESKKBResponseKind::Success || RecordKind == ESKKBResponseKind::Rejected)
	{
		if (RecordKind == ESKKBResponseKind::Success)
		{
			FinishSuccess(RecordPlay, RecordScore.PlayerId);
			UE_LOG(LogSKKBRecord, Log, TEXT("Uploaded request_id=%s code=%s"), *RecordPlay.RequestId, *RecordPlay.PlayerId);
		}
		else
		{
			DropRejected(RecordPlay, RecordPlay.LastError);
		}
		RecordPending.RemoveAtSwap(RecordIndex);
		// Either response proves the POST reached the application. A trial can now drain the rest.
		bWriteBlocked = false;
		SetOnlineState(ESKKBOnlineState::Online);
		TryStartUpload(false);
	}
	else if (RecordKind == ESKKBResponseKind::ConfigError || RecordKind == ESKKBResponseKind::NotFound)
	{
		bWriteBlocked = true;
		LogConfigError(TEXT("upload"), RecordResult);
		SetOnlineState(ESKKBOnlineState::Misconfigured);
	}
	else
	{
		SetOnlineState(ESKKBOnlineState::Offline);
	}
}

void FSKKBRecordClient::Publish(const FRecordSubmit& Submission, FSKKBPlayRecord Record)
{
	if (Submission.Generation != DisplayGeneration)
	{
		return;
	}
	Record.Score = Submission.Play.Score;
	Record.MaxCombo = Submission.Play.MaxCombo;
	LastRecord = Record;
	if (OnRecorded)
	{
		OnRecorded(Record);
	}
}

void FSKKBRecordClient::SetOnlineState(ESKKBOnlineState State)
{
	if (OnlineState != State)
	{
		OnlineState = State;
		if (OnStateChanged)
		{
			OnStateChanged(State);
		}
	}
}

void FSKKBRecordClient::SetForceOffline(bool bForce)
{
	if (!bForce && !bForceOffline)
	{
		// Releasing when not forced must not reset the online state or restart the probe interval.
		return;
	}
	bForceOffline = bForce;
	if (bForce)
	{
		CancelUpload();
		if (ProbeHandle != 0)
		{
			const int32 RecordProbeHandle = ProbeHandle;
			ProbeHandle = 0;
			Cancel(RecordProbeHandle);
		}
		if (ActiveSubmit)
		{
			FallBack(ESKKBOnlineState::Offline);
		}
		else
		{
			SetOnlineState(ESKKBOnlineState::Offline);
		}
		return;
	}
	LastProbeSentAt.Reset();
	SetOnlineState(ESKKBOnlineState::Unknown);
}

void FSKKBRecordClient::GetRankings(int32 Offset, int32 Count, TFunction<void(bool, const TArray<FSKKBRankingEntry>&)> OnDone)
{
	if (bForceOffline)
	{
		// Forced offline means no network at all, reads included; fail fast without a GET.
		OnDone(false, {});
		return;
	}
	const FString RecordPath = FString::Printf(TEXT("/api/rankings?offset=%d&count=%d"), Offset, Count);
	Send(MakeRequest(TEXT("GET"), RecordPath, Config.ProbeTimeoutS),
		[RecordDone = MoveTemp(OnDone)](const FSKKBHttpResult& RecordResult)
		{
			TArray<FSKKBRankingEntry> RecordEntries;
			const bool bRecordOk = SKKBRecordProtocol::Classify(RecordResult) == SKKBRecordProtocol::ESKKBResponseKind::Success
				&& SKKBRecordProtocol::ParseRankings(RecordResult.Body, RecordEntries);
			RecordDone(bRecordOk, RecordEntries);
		});
}

FString FSKKBRecordClient::SafeLogText(FString Text) const
{
	// Do not trust error text or response headers to be free of echoed credentials.
	for (const FString* RecordCredential : {&Config.Secrets.ClientId, &Config.Secrets.ClientSecret})
	{
		if (!RecordCredential->IsEmpty() && Text.Contains(*RecordCredential, ESearchCase::CaseSensitive))
		{
			return TEXT("[redacted]");
		}
	}
	return Text.ReplaceCharWithEscapedChar();
}

void FSKKBRecordClient::LogConfigError(const TCHAR* Operation, const FSKKBHttpResult& Result)
{
	const FString RecordMessage = FString::Printf(TEXT("Record server configuration error: %s status=%d Content-Type=%s"),
		Operation, Result.Status, *SafeLogText(Result.ContentType));
	if (!bLoggedConfigError)
	{
		bLoggedConfigError = true;
		UE_LOG(LogSKKBRecord, Error, TEXT("%s"), *RecordMessage);
	}
	else
	{
		UE_LOG(LogSKKBRecord, Log, TEXT("%s"), *RecordMessage);
	}
}
