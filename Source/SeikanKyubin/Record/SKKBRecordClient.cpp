#include "Record/SKKBRecordClient.h"

#include "Record/SKKBRecordProtocol.h"

FSKKBRecordClient::FSKKBRecordClient(const FConfig& InConfig, TSharedRef<ISKKBRecordTransport> InTransport, FClock InClock)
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

void FSKKBRecordClient::Submit(int32 Score, int32 MaxCombo)
{
	const double RecordNow = Clock.NowSeconds();
	BeginPending();
	LastRecord.Score = Score;
	LastRecord.MaxCombo = MaxCombo;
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
	RecordSubmit.Play.PlayedAtUtc = RecordSubmit.Play.CreatedUtc = Clock.UtcNow();

	if (bForceOffline || OnlineState == ESKKBOnlineState::Offline || OnlineState == ESKKBOnlineState::Misconfigured)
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
	auto RecordRequest = MakeRequest(TEXT("POST"), TEXT("/api/scores"), RecordTimeout);
	RecordRequest.Headers.Add(TEXT("Content-Type"), TEXT("application/json"));
	RecordRequest.Body = SKKBRecordProtocol::ScoreBody(RecordSubmit.Play);
	RecordSubmit.Handle = Send(RecordRequest, [this](const FSKKBHttpResult& RecordResult) { OnSubmitResult(RecordResult); });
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
			// A probe proves the server is reachable, not that it accepts writes. A blocked write stays
			// visible as Misconfigured even after the state was moved by a transient probe or forced offline.
			SetOnlineState(bWriteBlocked ? ESKKBOnlineState::Misconfigured : ESKKBOnlineState::Online);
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
	const int32 RecordWholeSeconds = FMath::RoundToInt32(FMath::Abs(Skew));
	UE_LOG(LogSKKBRecord, Warning, TEXT("Clock is %d s %s the server"), RecordWholeSeconds,
		Skew >= 0.0 ? TEXT("ahead of") : TEXT("behind"));
}

void FSKKBRecordClient::OnSubmitResult(const FSKKBHttpResult& Result)
{
	using namespace SKKBRecordProtocol;
	const double RecordNow = Clock.NowSeconds();
	ActiveSubmit->Handle = 0;
	if (RecordNow >= ActiveSubmit->Deadline)
	{
		FallBack(ESKKBOnlineState::Offline);
		return;
	}

	const auto RecordKind = Classify(Result);
	FSKKBScoreResponse RecordScore;
	if (RecordKind == ESKKBResponseKind::Success && ParseScoreResponse(Result.Body, RecordScore))
	{
		const auto RecordFinished = TakeSubmit();
		FSKKBPlayRecord RecordValue;
		RecordValue.Status = ESKKBPlayRecordStatus::Online;
		RecordValue.PlayCode = RecordScore.PlayerId;
		RecordValue.Rank = RecordScore.Rank;
		RecordValue.Total = RecordScore.Total;
		RecordValue.CardUrl = CardUrl(Config.Endpoint.CardUrlTemplate, RecordValue.PlayCode);
		bWriteBlocked = false;
		SetOnlineState(ESKKBOnlineState::Online);
		Publish(RecordFinished, MoveTemp(RecordValue));
		return;
	}
	if (RecordKind == ESKKBResponseKind::Rejected)
	{
		const auto RecordFinished = TakeSubmit();
		UE_LOG(LogSKKBRecord, Error, TEXT("Score rejected request_id=%s error=%s"),
			*RecordFinished.Play.RequestId, *SafeLogText(ServerError(Result.Body)));
		FSKKBPlayRecord RecordFailed;
		RecordFailed.Status = ESKKBPlayRecordStatus::Failed;
		Publish(RecordFinished, MoveTemp(RecordFailed));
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
	if (NewState)
	{
		SetOnlineState(*NewState);
	}
	FSKKBPlayRecord RecordOffline;
	RecordOffline.Status = ESKKBPlayRecordStatus::Offline;
	Publish(RecordFinished, MoveTemp(RecordOffline));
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
	bForceOffline = bForce;
	if (bForce)
	{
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
