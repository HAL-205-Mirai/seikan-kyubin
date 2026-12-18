#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Record/SKKBRecordClient.h"
#include "Record/SKKBRecordCodes.h"
#include "Record/SKKBRecordQueue.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "Serialization/JsonSerializer.h"

BEGIN_DEFINE_SPEC(FSKKBRecordOfflineSpec, "SKKB.Record.Offline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FRecordFake = FSKKBRecordFakeTransport;
	FSKKBRecordClient::FConfig RecordConfig;
	TSharedPtr<FRecordFake> RecordHttp;
	TUniquePtr<FSKKBRecordClient> RecordClient;
	TArray<FSKKBPlayRecord> RecordEvents;
	TArray<ESKKBOnlineState> RecordStates;
	double RecordNow = 0;

	void Start(FSKKBRecordFileOps RecordOps = {})
	{
		RecordHttp = MakeShared<FRecordFake>();
		FSKKBRecordClient::FClock RecordClock;
		RecordClock.NowSeconds = [this]() { return RecordNow; };
		RecordClock.UtcNow = [this]() { return FDateTime(2026, 7, 2, 12) + FTimespan::FromSeconds(RecordNow); };
		RecordClient = MakeUnique<FSKKBRecordClient>(RecordConfig, RecordHttp.ToSharedRef(), RecordClock, MoveTemp(RecordOps));
		RecordClient->OnRecorded = [this](const FSKKBPlayRecord& RecordPlay) { RecordEvents.Add(RecordPlay); };
		RecordClient->OnStateChanged = [this](ESKKBOnlineState RecordState) { RecordStates.Add(RecordState); };
	}

	bool Requests(int32 RecordCount)
	{
		return TestEqual(TEXT("request count"), RecordHttp->Requests.Num(), RecordCount);
	}

	void Probe(double RecordTime = 0)
	{
		const int32 RecordIndex = RecordHttp->Requests.Num();
		RecordNow = RecordTime;
		RecordClient->Tick();
		if (!Requests(RecordIndex + 1)) return;
		TestEqualSensitive(TEXT("probe"), RecordHttp->Requests[RecordIndex].Request.Verb, TEXT("GET"));
		RecordHttp->Complete(RecordIndex, FRecordFake::Json(200, TEXT("[]")));
	}

	static FSKKBHttpResult Success(const FString& RecordCode = TEXT("4K7M2P"))
	{
		return FRecordFake::Json(201, FString::Printf(
			TEXT(R"({"player_id":"%s","rank":2,"total":3,"datetime":"2026-07-02T12:00:00.000Z"})"), *RecordCode));
	}

	FString Field(const FString& RecordBody, const TCHAR* RecordKey)
	{
		TSharedPtr<FJsonObject> RecordObject;
		FString RecordValue;
		TestTrue(RecordKey, FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(RecordBody), RecordObject)
			&& RecordObject->TryGetStringField(RecordKey, RecordValue));
		return RecordValue;
	}

	FString Path(const FString& RecordId, const TCHAR* RecordFolder = TEXT("pending")) const
	{
		const FString RecordDir = RecordConfig.QueueRoot / TEXT("dev") / RecordFolder;
		TArray<FString> RecordNames;
		IFileManager::Get().FindFiles(RecordNames, *(RecordDir / (RecordId + TEXT(".*.json"))), true, false);
		int64 RecordHighest = 0;
		for (const FString& RecordName : RecordNames)
		{
			RecordHighest = FMath::Max(RecordHighest, FCString::Atoi64(*FPaths::GetExtension(FPaths::GetBaseFilename(RecordName))));
		}
		return RecordDir / FString::Printf(TEXT("%s.%lld.json"), *RecordId, RecordHighest);
	}

	FString Read(const FString& RecordPath)
	{
		FString RecordText;
		TestTrue(TEXT("read queue file"), FFileHelper::LoadFileToString(RecordText, *RecordPath));
		return RecordText;
	}

	FString Body(int32 RecordIndex)
	{
		if (!TestTrue(TEXT("request sent"), RecordHttp->Requests.IsValidIndex(RecordIndex))) return {};
		const auto& RecordRequest = RecordHttp->Requests[RecordIndex].Request;
		TestEqualSensitive(TEXT("POST"), RecordRequest.Verb, TEXT("POST"));
		return RecordRequest.Body;
	}

	FString Seed(int32 RecordNumber = 1, const FString& RecordCode = TEXT("Y2A3B4"), int32 RecordMinute = 0,
		ESKKBPlayState RecordState = ESKKBPlayState::Queued, int32 DurationS = 180)
	{
		FSKKBPlayData RecordPlay;
		RecordPlay.Environment = RecordConfig.Endpoint.Environment;
		RecordPlay.RequestId = FGuid(0, 0, 0, RecordNumber).ToString(EGuidFormats::DigitsWithHyphensLower);
		RecordPlay.PlayerId = RecordCode;
		RecordPlay.State = RecordState;
		RecordPlay.Score = 80;
		RecordPlay.MaxCombo = 2;
		RecordPlay.DurationS = DurationS;
		RecordPlay.CreatedUtc = RecordPlay.PlayedAtUtc = FDateTime(2026, 7, 2, 10, RecordMinute);
		FSKKBRecordQueue RecordStore(RecordConfig.QueueRoot, RecordPlay.Environment);
		TestTrue(TEXT("seed pending"), RecordStore.SavePending(RecordPlay));
		return RecordPlay.RequestId;
	}

	void CheckLog(const FSKKBRecordLogCapture& RecordCapture, const TCHAR* RecordFragment,
		ELogVerbosity::Type RecordLevel = ELogVerbosity::Error)
	{
		TestEqual(RecordFragment, RecordCapture.Count(ELogVerbosity::Error, RecordFragment),
			RecordLevel == ELogVerbosity::Error ? 1 : 0);
		TestEqual(RecordFragment, RecordCapture.Count(ELogVerbosity::Warning, RecordFragment),
			RecordLevel == ELogVerbosity::Warning ? 1 : 0);
	}

	void CheckCode(const FString& RecordCode)
	{
		TestTrue(TEXT("Y venue code"), RecordCode.StartsWith(TEXT("Y")) && SKKBRecordCodes::IsValidVenueCode(RecordCode));
	}

	void CheckQueued(const FString& RecordId, const FString& RecordCode)
	{
		CheckCode(RecordCode);
		const FString RecordText = Read(Path(RecordId));
		TestEqualSensitive(TEXT("state"), Field(RecordText, TEXT("state")), TEXT("queued"));
		TestEqualSensitive(TEXT("saved code"), Field(RecordText, TEXT("player_id")), RecordCode);
		TestEqualSensitive(TEXT("history"), Read(FPaths::Combine(RecordConfig.QueueRoot,
			TEXT("dev/issued-codes.txt"))).TrimStartAndEnd(), RecordCode);
		TestEqual(TEXT("one queued"), RecordClient->GetQueuedCount(), 1);
	}

	void BlockWrites()
	{
		Start();
		Probe();
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		RecordHttp->Complete(1, FRecordFake::Html(401));
		TestTrue(TEXT("blocked"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
	}
END_DEFINE_SPEC(FSKKBRecordOfflineSpec)

void FSKKBRecordOfflineSpec::Define()
{
	BeforeEach([this]()
	{
		RecordNow = 0;
		RecordEvents.Reset();
		RecordStates.Reset();
		RecordConfig = {};
		RecordConfig.Endpoint.BaseUrl = TEXT("https://ranking.test");
		RecordConfig.Endpoint.CardUrlTemplate = TEXT("https://play.test/{PLAY_CODE}");
		RecordConfig.Secrets.ClientId = TEXT("dummy-id");
		RecordConfig.Secrets.ClientSecret = TEXT("dummy-secret");
		RecordConfig.SubmitAttemptTimeoutS = 10;
		RecordConfig.SubmitRetries = 2;
		RecordConfig.SubmitRetryDelayS = 1;
		RecordConfig.SubmitDeadlineS = 15;
		RecordConfig.ProbeIntervalS = 30;
		RecordConfig.ProbeTimeoutS = 5;
		RecordConfig.MachinePrefix = TEXT('Y');
		RecordConfig.QueueRoot = FPaths::Combine(FPaths::AutomationTransientDir(), FGuid::NewGuid().ToString());
		IFileManager::Get().MakeDirectory(*RecordConfig.QueueRoot, true);
	});

	AfterEach([this]()
	{
		RecordClient.Reset();
		RecordHttp.Reset();
		IFileManager::Get().DeleteDirectory(*RecordConfig.QueueRoot, false, true);
	});

	It("reports the environment queue and controls uploads through the subsystem", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		FSKKBRecordStartup RecordStartup;
		RecordStartup.bEnabled = true;
		RecordStartup.Config = RecordConfig;
		RecordHttp = MakeShared<FRecordFake>();
		FSKKBRecordLogCapture RecordCapture;
		RecordSub->StartForTest(RecordStartup, [this]() -> TSharedRef<ISKKBRecordTransport> { return RecordHttp.ToSharedRef(); });
		const FString RecordDir = FPaths::Combine(RecordConfig.QueueRoot, TEXT("dev"));
		TestEqual(TEXT("startup prefix"), RecordCapture.Count(ELogVerbosity::Display, TEXT("prefix=Y")), 1);
		TestEqual(TEXT("startup directory"), RecordCapture.Count(ELogVerbosity::Display, *RecordDir), 1);
		RecordSub->SetForceOffline(true);
		RecordSub->SubmitScore(50, 3);
		RecordSub->Flush();
		Requests(0);
		TestEqual(TEXT("subsystem count"), RecordSub->GetQueuedCount(), 1);
		const FString RecordStatus = RecordSub->DescribeStatus();
		TestTrue(TEXT("prefix"), RecordStatus.Contains(TEXT("prefix=Y")));
		TestTrue(TEXT("queued"), RecordStatus.Contains(TEXT("queued=1")));
		TestTrue(TEXT("directory"), RecordStatus.Contains(RecordDir));
		RecordSub->SetForceOffline(false);
		RecordSub->Flush();
		if (Requests(1))
		{
			RecordHttp->Complete(0, Success(RecordSub->GetLastPlayRecord().PlayCode));
			TestEqual(TEXT("drained"), RecordSub->GetQueuedCount(), 0);
		}
		RecordSub->Deinitialize();
	});

	It("saves submitting without a code before POST and removes it on success", [this]()
	{
		Start();
		Probe();
		RecordHttp->OnSend = [this](const FSKKBHttpRequest& RecordRequest)
		{
			TestEqualSensitive(TEXT("verb"), RecordRequest.Verb, TEXT("POST"));
			const FString RecordPath = Path(Field(RecordRequest.Body, TEXT("request_id")));
			if (!TestTrue(TEXT("pending exists before POST"), IFileManager::Get().FileExists(*RecordPath))) return;
			const FString RecordText = Read(RecordPath);
			TestEqualSensitive(TEXT("state"), Field(RecordText, TEXT("state")), TEXT("submitting"));
			TestFalse(TEXT("no player_id"), RecordText.Contains(TEXT("player_id")));
		};
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		RecordHttp->Complete(1, Success());
		TArray<FString> RecordFiles;
		IFileManager::Get().FindFiles(RecordFiles, *FPaths::Combine(RecordConfig.QueueRoot, TEXT("dev/pending/*")), true, false);
		TestTrue(TEXT("empty pending"), RecordFiles.IsEmpty());
	});

	It("queues after three 503s and replays the original play once on recovery", [this]()
	{
		Start();
		Probe();
		RecordClient->Submit(50, 3, 300);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		for (int32 RecordAttempt = 1; RecordAttempt <= 3; ++RecordAttempt)
		{
			if (!Requests(RecordAttempt + 1)) return;
			TestTrue(TEXT("unchanged duration"), Body(RecordAttempt).Contains(TEXT("\"duration_s\":300,")));
			RecordHttp->Complete(RecordAttempt, FRecordFake::Json(503, TEXT("{}")));
			RecordNow = RecordAttempt;
			RecordClient->Tick();
		}
		if (!TestEqual(TEXT("one result"), RecordEvents.Num(), 1)) return;
		const auto RecordPlay = RecordEvents[0];
		TestTrue(TEXT("offline"), RecordPlay.Status == ESKKBPlayRecordStatus::Offline);
		TestEqualSensitive(TEXT("card"), RecordPlay.CardUrl, TEXT("https://play.test/") + RecordPlay.PlayCode);
		CheckQueued(RecordId, RecordPlay.PlayCode);
		Requests(4);
		Probe(30);
		RecordClient->Flush();
		if (!Requests(6)) return;
		const FString RecordBody = Body(5);
		TestTrue(TEXT("original duration"), RecordBody.Contains(TEXT("\"duration_s\":300,")));
		TestEqualSensitive(TEXT("same id"), Field(RecordBody, TEXT("request_id")), RecordId);
		TestEqualSensitive(TEXT("same code"), Field(RecordBody, TEXT("player_id")), RecordPlay.PlayCode);
		TestEqualSensitive(TEXT("original time"), Field(RecordBody, TEXT("datetime")), TEXT("2026-07-02T12:00:00.000Z"));
		TestEqual(TEXT("upload timeout"), RecordHttp->Requests[5].Request.TimeoutS, 10.f);
		RecordHttp->Complete(5, Success(RecordPlay.PlayCode));
		TestEqual(TEXT("drained"), RecordClient->GetQueuedCount(), 0);
		TestFalse(TEXT("removed"), IFileManager::Get().FileExists(*Path(RecordId)));
		TestEqual(TEXT("quiet upload"), RecordEvents.Num(), 1);
	});

	for (int32 RecordStatus : {400, 409})
	{
		It(FString::Printf(TEXT("drops an upload rejected with %d and logs its identifiers"), RecordStatus), [this, RecordStatus]()
		{
			const FString RecordId = Seed();
			// Writing the pending file is made to fail: a terminal result must not try to save the attempt at all,
			// so no warning can come from this lock. The dropped archive still writes normally.
			FSKKBRecordFileOps RecordOps;
			RecordOps.WriteText = [](const FString& RecordPath, const FString& RecordText)
			{
				if (RecordPath.Contains(TEXT("pending")))
				{
					return false;
				}
				return FFileHelper::SaveStringToFile(RecordText, *RecordPath,
					FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			};
			Start(RecordOps);
			Probe();
			if (!Requests(2)) return;
			const FString RecordFragment = TEXT("request_id=") + RecordId + TEXT(" code=Y2A3B4 error=invalid play");
			AddExpectedErrorPlain(RecordFragment, EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			RecordHttp->Complete(1, FRecordFake::Json(RecordStatus, TEXT(R"({"error":"invalid play"})")));
			CheckLog(RecordCapture, *RecordFragment);
			// A terminal result never writes the attempt metadata, so a lock on it cannot add a warning here.
			TestEqual(TEXT("no attempt-save warning"),
				RecordCapture.Count(ELogVerbosity::Warning, TEXT("Cannot save upload attempt")), 0);
			TestEqual(TEXT("no attempt-save error"),
				RecordCapture.Count(ELogVerbosity::Error, TEXT("Cannot save upload attempt")), 0);
			TestFalse(TEXT("removed"), IFileManager::Get().FileExists(*Path(RecordId)));
			const FString RecordDropped = Read(Path(RecordId, TEXT("dropped")));
			TestEqualSensitive(TEXT("server error"), Field(RecordDropped, TEXT("server_error")), TEXT("invalid play"));
			TestTrue(TEXT("counted"), RecordDropped.Contains(TEXT("\"attempts\":1")));
			TestEqual(TEXT("empty"), RecordClient->GetQueuedCount(), 0);
		});
	}

	It("redacts an echoed credential from the rejected upload and its log", [this]()
	{
		const FString RecordId = Seed();
		Start();
		Probe();
		if (!Requests(2)) return;
		AddExpectedErrorPlain(TEXT("Upload rejected"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, FRecordFake::Json(400, TEXT(R"({"error":"echo dummy-secret"})")));
		CheckLog(RecordCapture, TEXT("error=[redacted]"));
		TestEqual(TEXT("log safe"), RecordCapture.Count(ELogVerbosity::Error, TEXT("dummy-")), 0);
		TestFalse(TEXT("disk safe"), Read(Path(RecordId, TEXT("dropped"))).Contains(TEXT("dummy-")));
	});

	It("records a transient failure and waits for another successful probe", [this]()
	{
		const FString RecordId = Seed();
		Seed(2, TEXT("Y2A3B5"));
		Start();
		Probe();
		if (!Requests(2)) return;
		RecordHttp->Complete(1, FRecordFake::Json(503, TEXT("{}")));
		const FString RecordText = Read(Path(RecordId));
		TestTrue(TEXT("one attempt"), RecordText.Contains(TEXT("\"attempts\":1")));
		TestFalse(TEXT("last error"), Field(RecordText, TEXT("last_error")).IsEmpty());
		TestTrue(TEXT("offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		RecordNow = 29;
		RecordClient->Tick();
		Requests(2);
		Probe(30);
		if (Requests(4)) TestEqualSensitive(TEXT("same play"), Field(Body(3), TEXT("request_id")), RecordId);
	});

	It("keeps a mismatched code and continues with the next queued play", [this]()
	{
		const FString RecordFirstId = Seed(1, TEXT("Y2A3B4"));
		const FString RecordSecondId = Seed(2, TEXT("Y2A3B5"));
		Start();
		Probe();
		if (!Requests(2)) return;
		TestEqualSensitive(TEXT("the first upload"), Field(Body(1), TEXT("player_id")), TEXT("Y2A3B4"));
		const FString RecordWarning = FString::Printf(
			TEXT("Upload player_id mismatch request_id=%s expected=Y2A3B4 returned=Y2A3B6"), *RecordFirstId);
		AddExpectedErrorPlain(RecordWarning, EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, Success(TEXT("Y2A3B6")));
		CheckLog(RecordCapture, *RecordWarning, ELogVerbosity::Warning);
		// The POST reached the application: the state stays Online and the queue continues with the next entry.
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestEqual(TEXT("one transition"), RecordStates.Num(), 1);
		if (!Requests(3)) return;
		TestEqualSensitive(TEXT("the second upload"), Field(Body(2), TEXT("player_id")), TEXT("Y2A3B5"));
		RecordHttp->Complete(2, Success(TEXT("Y2A3B5")));
		TestEqual(TEXT("the mismatched entry is still queued"), RecordClient->GetQueuedCount(), 1);
		TestTrue(TEXT("the mismatched file is kept"), IFileManager::Get().FileExists(*Path(RecordFirstId)));
		TestFalse(TEXT("the second file is gone"), IFileManager::Get().FileExists(*Path(RecordSecondId)));

		// A new client has no skip set, so it tries the mismatched entry again.
		RecordClient.Reset();
		RecordEvents.Reset();
		RecordStates.Reset();
		Start();
		TestEqual(TEXT("the mismatched play is recovered"), RecordClient->GetQueuedCount(), 1);
		RecordClient->Flush();
		if (!Requests(1)) return;
		TestEqualSensitive(TEXT("the same code is retried"), Field(Body(0), TEXT("player_id")), TEXT("Y2A3B4"));
		// An invalid success body is still not a mismatch: the entry stays and the state goes Offline.
		RecordHttp->Complete(0, FRecordFake::Json(200, TEXT(R"({"portal":true})")));
		TestTrue(TEXT("still queued"), Read(Path(RecordFirstId)).Contains(TEXT("\"attempts\":2")));
		TestTrue(TEXT("offline for an invalid body"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
	});

	It("uploads one at a time in creation order with request ID breaking ties", [this]()
	{
		const FString RecordNewest = Seed(1, TEXT("Y2A3B6"), 1);
		const FString RecordSecond = Seed(3, TEXT("Y2A3B5"));
		const FString RecordFirst = Seed(2);
		Start();
		Probe();
		if (!Requests(2)) return;
		TestEqualSensitive(TEXT("first"), Field(Body(1), TEXT("request_id")), RecordFirst);
		RecordHttp->Complete(1, Success(TEXT("Y2A3B4")));
		if (!Requests(3)) return;
		TestEqualSensitive(TEXT("second"), Field(Body(2), TEXT("request_id")), RecordSecond);
		RecordHttp->Complete(2, Success(TEXT("Y2A3B5")));
		if (!Requests(4)) return;
		TestEqualSensitive(TEXT("last"), Field(Body(3), TEXT("request_id")), RecordNewest);
	});

	It("excludes submitting plays and reserves the POST channel during retries", [this]()
	{
		Start();
		Probe();
		RecordClient->Submit(1, 1);
		RecordClient->Flush();
		TestEqual(TEXT("no queued plays"), RecordClient->GetQueuedCount(), 0);
		if (!Requests(2)) return;
		RecordClient->Submit(2, 1);
		if (!Requests(3)) return;
		RecordHttp->Complete(2, FRecordFake::NoConnection());
		RecordClient->Flush();
		Requests(3);
		TestEqual(TEXT("only first queued"), RecordClient->GetQueuedCount(), 1);
	});

	It("recovers an interrupted submission silently and uploads its new code", [this]()
	{
		const FString RecordId = Seed(1, TEXT(""), 0, ESKKBPlayState::Submitting, 60);
		Start();
		const FString RecordCode = Field(Read(Path(RecordId)), TEXT("player_id"));
		CheckQueued(RecordId, RecordCode);
		TestTrue(TEXT("no display"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::None);
		Requests(0);
		Probe();
		if (!Requests(2)) return;
		TestEqualSensitive(TEXT("recovered code"), Field(Body(1), TEXT("player_id")), RecordCode);
		TestTrue(TEXT("recovered duration"), Body(1).Contains(TEXT("\"duration_s\":60,")));
		RecordHttp->Complete(1, Success(RecordCode));
		TestTrue(TEXT("silent"), RecordEvents.IsEmpty());
		TestEqual(TEXT("empty"), RecordClient->GetQueuedCount(), 0);
	});

	It("cleans up already dropped pending files without uploading", [this]()
	{
		const FString RecordDropped = Seed(2);
		FSKKBRecordQueue RecordStore(RecordConfig.QueueRoot, ESKKBRecordEnvironment::Dev);
		auto RecordPlays = RecordStore.LoadPending();
		if (!TestEqual(TEXT("seeded"), RecordPlays.Num(), 1)) return;
		const FString RecordStale = Read(Path(RecordDropped));
		TestTrue(TEXT("archive"), RecordStore.MoveToDropped(RecordPlays[0], TEXT("bad")));
		TestTrue(TEXT("stale sibling"), FFileHelper::SaveStringToFile(RecordStale,
			*(RecordConfig.QueueRoot / TEXT("dev/pending") / (RecordDropped + TEXT(".1.json"))),
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
		Start();
		Probe();
		Requests(1);
		TestFalse(TEXT("dropped gone"), IFileManager::Get().FileExists(*Path(RecordDropped)));
	});

	It("isolates prod submissions from dev pending files", [this]()
	{
		const FString RecordId = Seed();
		RecordConfig.Endpoint.Environment = ESKKBRecordEnvironment::Prod;
		Start();
		Probe();
		Requests(1);
		TestEqual(TEXT("empty prod"), RecordClient->GetQueuedCount(), 0);
		RecordClient->SetForceOffline(true);
		RecordClient->Submit(2, 1);
		FSKKBRecordQueue RecordProd(RecordConfig.QueueRoot, ESKKBRecordEnvironment::Prod);
		TestEqual(TEXT("saved prod"), RecordProd.LoadPending().Num(), 1);
		TestTrue(TEXT("dev untouched"), IFileManager::Get().FileExists(*Path(RecordId)));
	});

	It("tries one blocked write per successful probe until a POST succeeds", [this]()
	{
		AddExpectedErrorPlain(TEXT("Record server configuration error"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		BlockWrites();
		const FString RecordCode = RecordClient->GetLastRecord().PlayCode;
		RecordClient->SetForceOffline(true);
		RecordClient->SetForceOffline(false);
		RecordNow = 1;
		RecordClient->Submit(60, 4);
		TestEqual(TEXT("blocked even while Unknown"), RecordClient->GetQueuedCount(), 2);
		if (!Requests(2)) return;
		int32 RecordOnlineEvents = 0;
		RecordClient->OnStateChanged = [&RecordOnlineEvents](ESKKBOnlineState RecordState)
		{
			if (RecordState == ESKKBOnlineState::Online) ++RecordOnlineEvents;
		};
		Probe(1);
		if (!Requests(4)) return;
		RecordHttp->Complete(3, FRecordFake::Json(503, TEXT("{}")));
		if (!Requests(4)) return;
		Probe(31);
		if (!Requests(6)) return;
		TestEqual(TEXT("no premature online"), RecordOnlineEvents, 0);
		TestEqualSensitive(TEXT("retry first"), Field(Body(5), TEXT("player_id")), RecordCode);
		RecordHttp->Complete(5, Success(RecordCode));
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestEqual(TEXT("one online event"), RecordOnlineEvents, 1);
		if (!Requests(7)) return;
		RecordHttp->Complete(6, Success(RecordClient->GetLastRecord().PlayCode));
		RecordClient->Submit(70, 5);
		if (Requests(8)) TestFalse(TEXT("foreground"), Body(7).Contains(TEXT("player_id")));
		CheckLog(RecordCapture, TEXT("Record server configuration error"));
	});

	It("clears a blocked write on a good probe when there is no coded play to try", [this]()
	{
		AddExpectedErrorPlain(TEXT("submit status=401"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("Cannot issue venue code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordConfig.VenueCodeMaxTries = 0;
		BlockWrites();
		Probe(30);
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		RecordClient->Submit(70, 5);
		Requests(4);
		CheckLog(RecordCapture, TEXT("submit status=401"));
		CheckLog(RecordCapture, TEXT("Cannot issue venue code"));
	});

	It("clears a blocked write when the only queued play is skipped for this run", [this]()
	{
		// No venue code can be drawn for the blocked foreground play, so the skipped entry stays the only
		// queued play and the probe has nothing uploadable to try.
		RecordConfig.VenueCodeMaxTries = 0;
		AddExpectedErrorPlain(TEXT("Upload player_id mismatch"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("submit status=401"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("Cannot issue venue code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		Seed();
		Start();
		Probe();
		if (!Requests(2)) return;
		// A valid success with another code keeps the play queued but skips it for the rest of this run.
		RecordHttp->Complete(1, Success(TEXT("Y2A3B6")));
		TestEqual(TEXT("still counted"), RecordClient->GetQueuedCount(), 1);
		// A foreground POST blocked at the WAF sets the write block. Venue issuance fails, so no uploadable
		// play joins the skipped one.
		RecordClient->Submit(50, 3);
		if (!Requests(3)) return;
		RecordHttp->Complete(2, FRecordFake::Html(401));
		TestTrue(TEXT("blocked"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		TestTrue(TEXT("failed fallback"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestEqual(TEXT("only the skipped play"), RecordClient->GetQueuedCount(), 1);
		TestFalse(TEXT("no code drawn"), IFileManager::Get().FileExists(*(RecordConfig.QueueRoot / TEXT("dev/issued-codes.txt"))));
		// A successful probe finds nothing uploadable: it tries no upload and clears the block instead, so
		// the next foreground POST tests the write route.
		Probe(30);
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		Requests(4);
		RecordClient->Submit(70, 5);
		if (!Requests(5)) return;
		TestFalse(TEXT("foreground POST"), Body(4).Contains(TEXT("player_id")));
		CheckLog(RecordCapture, TEXT("Upload player_id mismatch"), ELogVerbosity::Warning);
		CheckLog(RecordCapture, TEXT("submit status=401"));
		CheckLog(RecordCapture, TEXT("Cannot issue venue code"));
	});

	It("keeps trying the uploadable play beside a skipped one while writes are blocked", [this]()
	{
		RecordConfig.VenueCodeMaxTries = 0;
		AddExpectedErrorPlain(TEXT("Upload player_id mismatch"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("submit status=401"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("Cannot issue venue code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		const FString RecordSkippedId = Seed(1, TEXT("Y2A3B4"));
		const FString RecordUploadableId = Seed(2, TEXT("Y2A3B5"));
		Start();
		Probe();
		if (!Requests(2)) return;
		// The first upload returns another code and is skipped; the second play only starts uploading and
		// is left queued when a foreground submission cancels it.
		RecordHttp->Complete(1, Success(TEXT("Y2A3B6")));
		if (!Requests(3)) return;
		TestEqualSensitive(TEXT("the second play"), Field(Body(2), TEXT("player_id")), TEXT("Y2A3B5"));
		RecordClient->Submit(50, 3);
		TestTrue(TEXT("cancelled upload"), RecordHttp->Requests[2].bCancelled);
		if (!Requests(4)) return;
		RecordHttp->Complete(3, FRecordFake::Html(401));
		TestTrue(TEXT("blocked"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		TestTrue(TEXT("failed fallback"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestEqual(TEXT("skipped and uploadable"), RecordClient->GetQueuedCount(), 2);
		// The probe still tries the uploadable play while the block stays set; the skipped play does not
		// stop it and is not tried.
		Probe(30);
		if (!Requests(6)) return;
		TestEqualSensitive(TEXT("the uploadable play"), Field(Body(5), TEXT("player_id")), TEXT("Y2A3B5"));
		TestTrue(TEXT("still blocked"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		RecordHttp->Complete(5, Success(TEXT("Y2A3B5")));
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestEqual(TEXT("the skipped play remains"), RecordClient->GetQueuedCount(), 1);
		TestTrue(TEXT("skipped file kept"), IFileManager::Get().FileExists(*Path(RecordSkippedId)));
		TestFalse(TEXT("uploadable file retired"), IFileManager::Get().FileExists(*Path(RecordUploadableId)));
		CheckLog(RecordCapture, TEXT("Upload player_id mismatch"), ELogVerbosity::Warning);
		CheckLog(RecordCapture, TEXT("submit status=401"));
		CheckLog(RecordCapture, TEXT("Cannot issue venue code"));
	});

	It("continues after a rejected trial and accepts foreground writes again", [this]()
	{
		AddExpectedErrorPlain(TEXT("submit status=401"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("Upload rejected"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		BlockWrites();
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		RecordNow = 1;
		RecordClient->Submit(60, 4);
		RecordClient->Flush();
		if (!Requests(3)) return;
		RecordHttp->Complete(2, FRecordFake::Json(409, TEXT(R"({"error":"collision"})")));
		TestTrue(TEXT("dropped"), IFileManager::Get().FileExists(*Path(RecordId, TEXT("dropped"))));
		if (!Requests(4)) return;
		TestEqualSensitive(TEXT("next"), Field(Body(3), TEXT("player_id")), RecordClient->GetLastRecord().PlayCode);
		RecordClient->Submit(70, 5);
		Requests(5);
		CheckLog(RecordCapture, TEXT("submit status=401"));
		CheckLog(RecordCapture, TEXT("Upload rejected"));
	});

	It("blocks further writes on a missing upload route", [this]()
	{
		Seed();
		Start();
		Probe();
		if (!Requests(2)) return;
		AddExpectedErrorPlain(TEXT("upload status=404"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, FRecordFake::Json(404, TEXT("{}")));
		TestTrue(TEXT("misconfigured"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		RecordClient->Submit(70, 5);
		Requests(2);
		TestEqual(TEXT("both queued"), RecordClient->GetQueuedCount(), 2);
		CheckLog(RecordCapture, TEXT("upload status=404"));
	});

	It("forces offline immediately and ignores a cancelled upload until release", [this]()
	{
		Start();
		RecordClient->SetForceOffline(true);
		RecordClient->Submit(50, 3);
		const auto RecordPlay = RecordClient->GetLastRecord();
		TestTrue(TEXT("offline"), RecordPlay.Status == ESKKBPlayRecordStatus::Offline);
		CheckCode(RecordPlay.PlayCode);
		RecordClient->Flush();
		Requests(0);
		RecordClient->SetForceOffline(false);
		Probe();
		if (!Requests(2)) return;
		RecordClient->SetForceOffline(true);
		TestTrue(TEXT("cancelled"), RecordHttp->Requests[1].bCancelled);
		RecordHttp->ForceComplete(1, Success(RecordPlay.PlayCode));
		RecordClient->Flush();
		Requests(2);
		TestEqual(TEXT("still queued"), RecordClient->GetQueuedCount(), 1);
		RecordClient->SetForceOffline(false);
		Probe(1);
		Requests(4);
	});

	for (bool bRecordFailDrop : {false, true})
	{
		It(bRecordFailDrop ? "keeps pending if dropped cannot be written" : "drops a rejected foreground play", [this, bRecordFailDrop]()
		{
			FSKKBRecordFileOps RecordOps;
			if (bRecordFailDrop)
			{
				RecordOps.WriteText = [](const FString& RecordPath, const FString& RecordText)
				{
					return !RecordPath.Contains(TEXT("dropped")) && FFileHelper::SaveStringToFile(RecordText,
						*RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
				};
			}
			Start(RecordOps);
			Probe();
			RecordClient->Submit(50, 3);
			if (!Requests(2)) return;
			const FString RecordId = Field(Body(1), TEXT("request_id"));
			AddExpectedErrorPlain(TEXT("Score rejected"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			RecordHttp->Complete(1, FRecordFake::Json(400, TEXT(R"({"error":"bad score"})")));
			CheckLog(RecordCapture, TEXT("Score rejected"));
			if (bRecordFailDrop)
			{
				CheckLog(RecordCapture, TEXT("could not save dropped"));
			}
			else
			{
				// A foreground play has no venue code, so the rejection log must not print an empty code field.
				TestEqual(TEXT("no empty code field"), RecordCapture.Count(ELogVerbosity::Error, TEXT("code=")), 0);
			}
			TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
			TestEqual(TEXT("pending"), IFileManager::Get().FileExists(*Path(RecordId)), bRecordFailDrop);
			TestEqual(TEXT("dropped"), IFileManager::Get().FileExists(*Path(RecordId, TEXT("dropped"))), !bRecordFailDrop);
		});
	}

	for (int32 RecordStatus : {400, 409})
	{
		It(FString::Printf(TEXT("archives a %d rejection received exactly at the deadline"), RecordStatus), [this, RecordStatus]()
		{
			Start();
			Probe();
			RecordClient->Submit(50, 3);
			if (!Requests(2)) return;
			const FString RecordId = Field(Body(1), TEXT("request_id"));
			const FString RecordFragment = TEXT("Score rejected request_id=") + RecordId;
			AddExpectedErrorPlain(RecordFragment, EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			// Deliver the rejection at the exact deadline, before a tick can cancel the attempt. A definitive
			// rejection is final like a success: archiving it beats falling back and uploading it again.
			RecordNow = 15;
			RecordHttp->Complete(1, FRecordFake::Json(RecordStatus, TEXT(R"({"error":"invalid play"})")));
			CheckLog(RecordCapture, *RecordFragment);
			TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
			TestEqual(TEXT("no queued play"), RecordClient->GetQueuedCount(), 0);
			TestFalse(TEXT("pending removed"), IFileManager::Get().FileExists(*Path(RecordId)));
			const FString RecordDropped = Read(Path(RecordId, TEXT("dropped")));
			TestEqualSensitive(TEXT("archived state"), Field(RecordDropped, TEXT("state")), TEXT("submitting"));
			TestEqualSensitive(TEXT("server error"), Field(RecordDropped, TEXT("server_error")), TEXT("invalid play"));
			TestFalse(TEXT("no history"), IFileManager::Get().FileExists(*(RecordConfig.QueueRoot / TEXT("dev/issued-codes.txt"))));
			Requests(2);
			// The archive keeps the play out of the next run's uploads.
			RecordClient.Reset();
			RecordEvents.Reset();
			Start();
			TestEqual(TEXT("nothing recovered"), RecordClient->GetQueuedCount(), 0);
			Probe();
			RecordClient->Flush();
			Requests(1);
			TestTrue(TEXT("silent"), RecordEvents.IsEmpty());
			RecordClient.Reset();
		});
	}

	for (int32 RecordCase = 0; RecordCase < 5; ++RecordCase)
	{
		const TCHAR* RecordCases[] = {TEXT("online marker survives deletion failure"), TEXT("failed marker with clean retirement"),
			TEXT("failed marker and delete recover submitting"), TEXT("shutdown before response recovers submitting"),
			TEXT("upload marker prevents replay")};
		It(RecordCases[RecordCase], [this, RecordCase]()
		{
			const bool bRecordUpload = RecordCase == 4;
			bool bRecordLocked = RecordCase == 0 || RecordCase == 2 || bRecordUpload;
			FString RecordTrace;
			FSKKBRecordFileOps RecordOps;
			RecordOps.Delete = [&](const FString& RecordPath)
			{
				RecordTrace += TEXT("D");
				return !bRecordLocked && IFileManager::Get().Delete(*RecordPath);
			};
			RecordOps.WriteText = [&](const FString& RecordPath, const FString& RecordText)
			{
				const bool bRecordDone = RecordText.Contains(TEXT("\"done\""));
				RecordTrace += bRecordDone ? TEXT("M") : TEXT("W");
				if (bRecordDone && (RecordCase == 1 || RecordCase == 2)) return false;
				return FFileHelper::SaveStringToFile(RecordText, *RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			};
			if (bRecordUpload) Seed();
			Start(RecordOps);
			Probe();
			if (!bRecordUpload) RecordClient->Submit(50, 3);
			const FString RecordId = Field(Body(1), TEXT("request_id"));
			if (bRecordLocked) AddExpectedErrorPlain(TEXT("Cannot delete"), EAutomationExpectedErrorFlags::Contains, 1);
			if (RecordCase == 2) AddExpectedErrorPlain(TEXT("retirement could not be verified"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			if (RecordCase != 3)
			{
				RecordHttp->Complete(1, Success(bRecordUpload ? TEXT("Y2A3B4") : TEXT("4K7M2P")));
				if (!bRecordUpload) TestTrue(TEXT("published"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
				if (bRecordLocked) CheckLog(RecordCapture, TEXT("Cannot delete"), ELogVerbosity::Warning);
				if (RecordCase == 2) CheckLog(RecordCapture, *(RecordId + TEXT(" retirement could not be verified")));
				if (RecordCase == 0)
				{
					const FString RecordText = Read(Path(RecordId));
					TestEqualSensitive(TEXT("done"), Field(RecordText, TEXT("state")), TEXT("done"));
					TestEqualSensitive(TEXT("server"), Field(RecordText, TEXT("player_id")), TEXT("4K7M2P"));
				}
				if (RecordCase == 1) TestFalse(TEXT("empty"), IFileManager::Get().FileExists(*Path(RecordId)));
			}
			RecordClient.Reset();
			TestEqualSensitive(TEXT("before restart"), RecordTrace, bRecordUpload ? TEXT("MD") : RecordCase == 3 ? TEXT("W") : TEXT("WMD"));
			bRecordLocked = false;
			RecordEvents.Reset();
			Start(RecordOps);
			TestTrue(TEXT("silent"), RecordEvents.IsEmpty());
			RecordClient->Flush();
			if (RecordCase == 2 || RecordCase == 3)
			{
				if (Requests(1)) CheckQueued(RecordId, Field(Body(0), TEXT("player_id")));
			}
			else
			{
				Requests(0);
				TestEqual(TEXT("empty"), RecordClient->GetQueuedCount(), 0);
				TestFalse(TEXT("no issue"), IFileManager::Get().FileExists(*(RecordConfig.QueueRoot / TEXT("dev/issued-codes.txt"))));
			}
			RecordClient.Reset();
		});
	}

	It("disables venue issuance for the session after unreadable history", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordConfig.QueueRoot, ESKKBRecordEnvironment::Dev);
		TestTrue(TEXT("history"), RecordStore.AppendIssuedCode(TEXT("Y2A3B4")));
		FSKKBRecordFileOps RecordOps;
		RecordOps.ReadText = [](const FString& RecordPath, FString& RecordText)
		{
			return !RecordPath.EndsWith(TEXT(".txt")) && FFileHelper::LoadFileToString(RecordText, *RecordPath);
		};
		AddExpectedErrorPlain(TEXT("Cannot read issued"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("without history"), EAutomationExpectedErrorFlags::Contains, 2);
		FSKKBRecordLogCapture RecordCapture;
		Start(RecordOps);
		CheckLog(RecordCapture, TEXT("Cannot read issued"));
		Probe();
		RecordClient->Submit(50, 3);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		RecordNow = 15;
		RecordClient->Tick();
		TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestTrue(TEXT("no code"), RecordClient->GetLastRecord().PlayCode.IsEmpty());
		TestEqualSensitive(TEXT("recoverable"), Field(Read(Path(RecordId)), TEXT("state")), TEXT("submitting"));
		RecordClient->SetForceOffline(true);
		RecordClient->Submit(60, 4);
		TestEqual(TEXT("disabled"), RecordCapture.Count(ELogVerbosity::Error, TEXT("without history")), 2);
		TestEqual(TEXT("no warnings"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("without history")), 0);
	});

	It("disables venue issuance when the environment listing is incomplete", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.List = [](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			if (FPaths::GetCleanFilename(RecordDir) == TEXT("dev")) return false;
			IFileManager::Get().FindFiles(RecordNames, *(RecordDir / TEXT("*")), true, false);
			return true;
		};
		int32 RecordAppends = 0;
		RecordOps.AppendLine = [&RecordAppends](const FString&, const FString&)
		{
			++RecordAppends;
			return true;
		};
		AddExpectedErrorPlain(TEXT("Cannot list queue directory"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("without history"), EAutomationExpectedErrorFlags::Contains, 2);
		FSKKBRecordLogCapture RecordCapture;
		Start(RecordOps);
		CheckLog(RecordCapture, TEXT("Cannot list queue directory"));
		Probe();
		RecordClient->Submit(50, 3);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		RecordNow = 15;
		RecordClient->Tick();
		TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestTrue(TEXT("no code"), RecordClient->GetLastRecord().PlayCode.IsEmpty());
		TestEqualSensitive(TEXT("recoverable"), Field(Read(Path(RecordId)), TEXT("state")), TEXT("submitting"));
		RecordClient->SetForceOffline(true);
		RecordClient->Submit(60, 4);
		TestEqual(TEXT("refused twice"), RecordCapture.Count(ELogVerbosity::Error, TEXT("without history")), 2);
		TestEqual(TEXT("no warnings"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("without history")), 0);
		TestEqual(TEXT("no append"), RecordAppends, 0);
	});

	It("leaves submitting for recovery when venue code attempts are exhausted", [this]()
	{
		RecordConfig.VenueCodeMaxTries = 0;
		Start();
		Probe();
		RecordClient->Submit(50, 3);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		AddExpectedErrorPlain(TEXT("Cannot issue venue code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordNow = 15;
		RecordClient->Tick();
		CheckLog(RecordCapture, TEXT("Cannot issue venue code"));
		TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestEqualSensitive(TEXT("recoverable"), Field(Read(Path(RecordId)), TEXT("state")), TEXT("submitting"));
		TestEqual(TEXT("no upload"), RecordClient->GetQueuedCount(), 0);
	});

	It("keeps issuing different codes after a failed history append", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.AppendLine = [bRecordFail = true](const FString& RecordPath, const FString& RecordLine) mutable
		{
			if (bRecordFail)
			{
				bRecordFail = false;
				return false;
			}
			return FFileHelper::SaveStringToFile(RecordLine + TEXT("\n"), *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		};
		Start(RecordOps);
		RecordClient->SetRandomSeedForTest(424242);
		RecordClient->SetForceOffline(true);
		AddExpectedErrorPlain(TEXT("Cannot append issued code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		// Restarting the stream draws the first code again; the in-memory issued set must skip it.
		RecordClient->SetRandomSeedForTest(424242);
		RecordClient->Submit(60, 4);
		CheckLog(RecordCapture, TEXT("Cannot append issued code"));
		if (!TestEqual(TEXT("two results"), RecordEvents.Num(), 2)) return;
		CheckCode(RecordEvents[0].PlayCode);
		CheckCode(RecordEvents[1].PlayCode);
		TestTrue(TEXT("different"), RecordEvents[0].PlayCode != RecordEvents[1].PlayCode);
	});

	for (bool bRecordRestart : {true, false})
	{
		It(bRecordRestart ? "reissues after failed coded write" : "retires from memory after failed coded write", [this, bRecordRestart]()
		{
			int32 RecordWrites = 0;
			TArray<FString> RecordTrace;
			FSKKBRecordFileOps RecordOps;
			RecordOps.WriteText = [&RecordWrites, &RecordTrace](const FString& RecordPath, const FString& RecordText)
			{
				FString RecordOperation = TEXT("W:submitting");
				if (RecordText.Contains(TEXT("\"state\":\"done\"")))
				{
					RecordOperation = TEXT("W:done");
				}
				else if (RecordText.Contains(TEXT("\"state\":\"queued\"")))
				{
					RecordOperation = TEXT("W:queued");
				}
				RecordTrace.Add(RecordOperation);
				return ++RecordWrites != 2 && FFileHelper::SaveStringToFile(RecordText, *RecordPath,
					FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			};
			RecordOps.AppendLine = [&RecordTrace](const FString& RecordPath, const FString& RecordLine)
			{
				RecordTrace.Add(TEXT("A"));
				return FFileHelper::SaveStringToFile(RecordLine + TEXT("\n"), *RecordPath,
					FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
			};
			Start(RecordOps);
			Probe();
			RecordClient->Submit(50, 3);
			const FString RecordId = Field(Body(1), TEXT("request_id"));
			const TCHAR* RecordProblem = TEXT("not saved; may be lost if the game closes before the upload");
			AddExpectedErrorPlain(RecordProblem, EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			RecordNow = 15;
			RecordClient->Tick();
			CheckLog(RecordCapture, RecordProblem);
			const FString RecordCode = RecordClient->GetLastRecord().PlayCode;
			CheckCode(RecordCode);
			TestEqual(TEXT("submitting then queued"), RecordWrites, 2);
			const FString RecordBefore = FString::Join(RecordTrace, TEXT(" "));
			TestEqualSensitive(TEXT("order through destruction"), RecordBefore, TEXT("W:submitting A W:queued"));
			if (bRecordRestart)
			{
				RecordClient.Reset();
				TestEqualSensitive(TEXT("destruction adds nothing"), FString::Join(RecordTrace, TEXT(" ")), RecordBefore);
				Start(RecordOps);
				RecordClient->Flush();
				if (Requests(1))
				{
					TestEqualSensitive(TEXT("same request"), Field(Body(0), TEXT("request_id")), RecordId);
					const FString RecordNew = Field(Body(0), TEXT("player_id"));
					CheckCode(RecordNew);
					TestTrue(TEXT("different"), RecordNew != RecordCode);
				}
			}
			else
			{
				Probe(30);
				if (!Requests(4)) return;
				TestEqualSensitive(TEXT("code from memory"), Field(Body(3), TEXT("player_id")), RecordCode);
				RecordHttp->Complete(3, Success(RecordCode));
				TestFalse(TEXT("no pending"), IFileManager::Get().FileExists(*Path(RecordId)));
				RecordClient.Reset();
				Start(RecordOps);
				RecordClient->Flush();
				Requests(0);
			}
			RecordClient.Reset();
		});
	}

	It("continues the foreground POST after the initial save fails", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.WriteText = [](const FString&, const FString&) { return false; };
		Start(RecordOps);
		Probe();
		AddExpectedErrorPlain(TEXT("Cannot save submitting"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		RecordHttp->Complete(1, Success());
		CheckLog(RecordCapture, TEXT("Cannot save submitting"));
		TestTrue(TEXT("online"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
	});

	It("warns when attempt metadata cannot be saved and keeps retrying from memory", [this]()
	{
		Seed();
		FSKKBRecordFileOps RecordOps;
		RecordOps.WriteText = [](const FString&, const FString&) { return false; };
		Start(RecordOps);
		Probe();
		if (!Requests(2)) return;
		AddExpectedErrorPlain(TEXT("Cannot save upload attempt operation=SavePending"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, FRecordFake::TimedOut());
		CheckLog(RecordCapture, TEXT("Cannot save upload attempt operation=SavePending"), ELogVerbosity::Warning);
		RecordClient->Flush();
		Requests(3);
	});

	It("queues a superseded play without publishing it or its late response", [this]()
	{
		Start();
		Probe();
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		RecordClient->Submit(60, 4);
		if (!Requests(3)) return;
		TestTrue(TEXT("cancelled first"), RecordHttp->Requests[1].bCancelled);
		RecordHttp->ForceComplete(1, Success());
		CheckQueued(RecordId, Field(Read(Path(RecordId)), TEXT("player_id")));
		TestTrue(TEXT("silent"), RecordEvents.IsEmpty());
		TestTrue(TEXT("second pending"), RecordClient->IsPending());
		TestTrue(TEXT("new id"), Field(Body(2), TEXT("request_id")) != RecordId);
		RecordHttp->Complete(2, Success());
		if (TestEqual(TEXT("one result"), RecordEvents.Num(), 1)) TestEqual(TEXT("second"), RecordEvents[0].Score, 60);
	});

	It("preempts an upload and resumes it after foreground success", [this]()
	{
		const FString RecordId = Seed();
		Start();
		Probe();
		if (!Requests(2)) return;
		RecordClient->Submit(50, 3);
		if (!Requests(3)) return;
		TestTrue(TEXT("cancelled upload"), RecordHttp->Requests[1].bCancelled);
		RecordHttp->ForceComplete(1, Success(TEXT("Y2A3B4")));
		TestTrue(TEXT("still pending"), IFileManager::Get().FileExists(*Path(RecordId)));
		TestFalse(TEXT("foreground"), Body(2).Contains(TEXT("player_id")));
		RecordClient->Flush();
		Requests(3);
		RecordHttp->Complete(2, Success());
		if (Requests(4)) TestEqualSensitive(TEXT("same upload"), Body(3), Body(1));
	});

	It("repairs a failed history append before the upload retires the file", [this]()
	{
		int32 RecordAppends = 0;
		TArray<FString> RecordTrace;
		FSKKBRecordFileOps RecordOps;
		RecordOps.List = [&RecordTrace](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			RecordTrace.Add(FString::Printf(TEXT("L:%s"), *FPaths::GetCleanFilename(RecordDir)));
			IFileManager::Get().FindFiles(RecordNames, *(RecordDir / TEXT("*")), true, false);
			return true;
		};
		RecordOps.Delete = [&RecordTrace](const FString& RecordPath)
		{
			RecordTrace.Add(TEXT("D"));
			return IFileManager::Get().Delete(*RecordPath);
		};
		RecordOps.AppendLine = [&RecordAppends, &RecordTrace](const FString& RecordPath, const FString& RecordLine)
		{
			RecordTrace.Add(TEXT("A"));
			if (++RecordAppends == 1)
			{
				return false;
			}
			return FFileHelper::SaveStringToFile(RecordLine + TEXT("\n"), *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		};
		RecordOps.WriteText = [&RecordTrace](const FString& RecordPath, const FString& RecordText)
		{
			FString RecordOperation = TEXT("W:submitting");
			if (RecordText.Contains(TEXT("\"state\":\"done\"")))
			{
				RecordOperation = TEXT("W:done");
			}
			else if (RecordText.Contains(TEXT("\"state\":\"queued\"")))
			{
				RecordOperation = TEXT("W:queued");
			}
			RecordTrace.Add(RecordOperation);
			return FFileHelper::SaveStringToFile(RecordText, *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		};
		Start(RecordOps);
		RecordClient->SetForceOffline(true);
		AddExpectedErrorPlain(TEXT("Cannot append issued code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		CheckLog(RecordCapture, TEXT("Cannot append issued code"));
		const FString RecordCode = RecordClient->GetLastRecord().PlayCode;
		CheckCode(RecordCode);
		RecordClient->SetForceOffline(false);
		RecordClient->Flush();
		if (!Requests(1)) return;
		const FString RecordId = Field(Body(0), TEXT("request_id"));
		// Observe only the completion: a scan or delete before the repair would otherwise be lost in the setup.
		RecordTrace.Reset();
		RecordHttp->Complete(0, Success(RecordCode));
		TestFalse(TEXT("the last copy is retired"), IFileManager::Get().FileExists(*Path(RecordId)));
		int32 RecordFirstRetirement = INDEX_NONE;
		for (int32 RecordI = 0; RecordI < RecordTrace.Num(); ++RecordI)
		{
			if (RecordTrace[RecordI].StartsWith(TEXT("L:pending")) || RecordTrace[RecordI].StartsWith(TEXT("L:dropped"))
				|| RecordTrace[RecordI].StartsWith(TEXT("W:")) || RecordTrace[RecordI].StartsWith(TEXT("D")))
			{
				RecordFirstRetirement = RecordI;
				break;
			}
		}
		const int32 RecordDone = RecordTrace.IndexOfByKey(TEXT("W:done"));
		TestEqualSensitive(TEXT("environment lookup first"), RecordTrace.IsValidIndex(0) ? RecordTrace[0] : FString(),
			TEXT("L:dev"));
		TestEqualSensitive(TEXT("repair second"), RecordTrace.IsValidIndex(1) ? RecordTrace[1] : FString(), TEXT("A"));
		TestTrue(TEXT("repair before retirement"), RecordFirstRetirement > 1);
		TestTrue(TEXT("repair before marker"), RecordDone > 1);
		TestEqual(TEXT("one marker write"), RecordTrace.FilterByPredicate(
			[](const FString& RecordOperation) { return RecordOperation == TEXT("W:done"); }).Num(), 1);
		TestEqual(TEXT("one repair append"), RecordTrace.FilterByPredicate(
			[](const FString& RecordOperation) { return RecordOperation == TEXT("A"); }).Num(), 1);
		TestEqual(TEXT("both appends"), RecordAppends, 2);

		// The repaired history is now the only durable record of the code.
		RecordClient.Reset();
		FSKKBRecordQueue RecordStore(RecordConfig.QueueRoot, ESKKBRecordEnvironment::Dev);
		TSet<FString> RecordCodes;
		TestTrue(TEXT("the code survives the restart"), RecordStore.LoadIssuedCodes(RecordCodes) && RecordCodes.Contains(RecordCode));
	});

	It("logs one repair error when the history still cannot be appended", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.AppendLine = [](const FString&, const FString&) { return false; };
		Start(RecordOps);
		RecordClient->SetForceOffline(true);
		AddExpectedErrorPlain(TEXT("Cannot append issued code"), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("Cannot repair issued code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		const FString RecordCode = RecordClient->GetLastRecord().PlayCode;
		RecordClient->SetForceOffline(false);
		RecordClient->Flush();
		if (!Requests(1)) return;
		const FString RecordId = Field(Body(0), TEXT("request_id"));
		RecordHttp->Complete(0, Success(RecordCode));
		const FString RecordIssue = FString::Printf(TEXT("Cannot append issued code request_id=%s code=%s"),
			*RecordId, *RecordCode);
		const FString RecordRepair = FString::Printf(TEXT("Cannot repair issued code request_id=%s code=%s"),
			*RecordId, *RecordCode);
		CheckLog(RecordCapture, *RecordIssue);
		TestEqual(TEXT("one repair error"), RecordCapture.Count(ELogVerbosity::Error, *RecordRepair), 1);
		TestEqual(TEXT("no repair warning"), RecordCapture.Count(ELogVerbosity::Warning, *RecordRepair), 0);
	});
}

#endif
