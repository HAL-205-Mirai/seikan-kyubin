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
	double RecordNow = 0;

	void Start(FSKKBRecordFileOps RecordOps = {})
	{
		RecordHttp = MakeShared<FRecordFake>();
		FSKKBRecordClient::FClock RecordClock;
		RecordClock.NowSeconds = [this]() { return RecordNow; };
		RecordClock.UtcNow = [this]() { return FDateTime(2026, 7, 2, 12) + FTimespan::FromSeconds(RecordNow); };
		RecordClient = MakeUnique<FSKKBRecordClient>(RecordConfig, RecordHttp.ToSharedRef(), RecordClock, MoveTemp(RecordOps));
		RecordClient->OnRecorded = [this](const FSKKBPlayRecord& RecordPlay) { RecordEvents.Add(RecordPlay); };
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
		return FPaths::Combine(RecordConfig.QueueRoot, TEXT("dev"), RecordFolder, RecordId + TEXT(".json"));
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
		ESKKBPlayState RecordState = ESKKBPlayState::Queued)
	{
		FSKKBPlayData RecordPlay;
		RecordPlay.Environment = RecordConfig.Endpoint.Environment;
		RecordPlay.RequestId = FGuid(0, 0, 0, RecordNumber).ToString(EGuidFormats::DigitsWithHyphensLower);
		RecordPlay.PlayerId = RecordCode;
		RecordPlay.State = RecordState;
		RecordPlay.Score = 80;
		RecordPlay.MaxCombo = 2;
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
		RecordClient->Submit(50, 3);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		for (int32 RecordAttempt = 1; RecordAttempt <= 3; ++RecordAttempt)
		{
			if (!Requests(RecordAttempt + 1)) return;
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
			Start();
			Probe();
			if (!Requests(2)) return;
			const FString RecordFragment = TEXT("request_id=") + RecordId + TEXT(" code=Y2A3B4 error=invalid play");
			AddExpectedErrorPlain(RecordFragment, EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			RecordHttp->Complete(1, FRecordFake::Json(RecordStatus, TEXT(R"({"error":"invalid play"})")));
			CheckLog(RecordCapture, *RecordFragment);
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

	It("keeps a mismatched code and an invalid success body for later", [this]()
	{
		const FString RecordId = Seed();
		Start();
		Probe();
		if (!Requests(2)) return;
		AddExpectedErrorPlain(TEXT("Upload player_id mismatch"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, Success(TEXT("y2a3b4")));
		CheckLog(RecordCapture, TEXT("Upload player_id mismatch"), ELogVerbosity::Warning);
		TestTrue(TEXT("kept"), IFileManager::Get().FileExists(*Path(RecordId)));
		TestTrue(TEXT("offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		RecordClient->Flush();
		if (!Requests(3)) return;
		RecordHttp->Complete(2, FRecordFake::Json(200, TEXT(R"({"portal":true})")));
		TestTrue(TEXT("still queued"), Read(Path(RecordId)).Contains(TEXT("\"attempts\":2")));
		TestTrue(TEXT("offline again"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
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
		const FString RecordId = Seed(1, TEXT(""), 0, ESKKBPlayState::Submitting);
		Start();
		const FString RecordCode = Field(Read(Path(RecordId)), TEXT("player_id"));
		CheckQueued(RecordId, RecordCode);
		TestTrue(TEXT("no display"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::None);
		Requests(0);
		Probe();
		if (!Requests(2)) return;
		TestEqualSensitive(TEXT("recovered code"), Field(Body(1), TEXT("player_id")), RecordCode);
		RecordHttp->Complete(1, Success(RecordCode));
		TestTrue(TEXT("silent"), RecordEvents.IsEmpty());
		TestEqual(TEXT("empty"), RecordClient->GetQueuedCount(), 0);
	});

	It("cleans up done and already dropped pending files without uploading", [this]()
	{
		const FString RecordDone = Seed(1, TEXT("4K7M2P"), 0, ESKKBPlayState::Done);
		const FString RecordDropped = Seed(2);
		TestTrue(TEXT("seed dropped"), FFileHelper::SaveStringToFile(Read(Path(RecordDropped)),
			*Path(RecordDropped, TEXT("dropped")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
		Start();
		Probe();
		Requests(1);
		TestFalse(TEXT("done gone"), IFileManager::Get().FileExists(*Path(RecordDone)));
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
			if (bRecordFailDrop) CheckLog(RecordCapture, TEXT("could not save dropped"));
			TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
			TestEqual(TEXT("pending"), IFileManager::Get().FileExists(*Path(RecordId)), bRecordFailDrop);
			TestEqual(TEXT("dropped"), IFileManager::Get().FileExists(*Path(RecordId, TEXT("dropped"))), !bRecordFailDrop);
		});
	}

	It("marks an undeletable success done and retires it at restart", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.Delete = [](const FString&) { return false; };
		Start(RecordOps);
		Probe();
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		RecordHttp->Complete(1, Success());
		const FString RecordText = Read(Path(RecordId));
		TestEqualSensitive(TEXT("done"), Field(RecordText, TEXT("state")), TEXT("done"));
		TestEqualSensitive(TEXT("server code"), Field(RecordText, TEXT("player_id")), TEXT("4K7M2P"));
		RecordClient.Reset();
		Start();
		Probe();
		Requests(1);
		TestFalse(TEXT("retired"), IFileManager::Get().FileExists(*Path(RecordId)));
	});

	It("logs failed cleanup but never uploads the acknowledged play in this session", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.Delete = [](const FString&) { return false; };
		RecordOps.WriteText = [](const FString& RecordPath, const FString& RecordText)
		{
			return !RecordText.Contains(TEXT("\"done\"")) && FFileHelper::SaveStringToFile(RecordText,
				*RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		};
		Start(RecordOps);
		Probe();
		RecordClient->Submit(50, 3);
		if (!Requests(2)) return;
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		AddExpectedErrorPlain(TEXT("could not mark done"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, Success());
		CheckLog(RecordCapture, TEXT("could not mark done"));
		CheckLog(RecordCapture, *RecordId);
		TestTrue(TEXT("online"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
		Probe(30);
		Requests(3);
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
		RecordClient->SetForceOffline(true);
		AddExpectedErrorPlain(TEXT("Cannot append issued code"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		RecordClient->Submit(60, 4);
		CheckLog(RecordCapture, TEXT("Cannot append issued code"));
		if (!TestEqual(TEXT("two results"), RecordEvents.Num(), 2)) return;
		CheckCode(RecordEvents[0].PlayCode);
		CheckCode(RecordEvents[1].PlayCode);
		TestTrue(TEXT("different"), RecordEvents[0].PlayCode != RecordEvents[1].PlayCode);
	});

	It("uploads from memory after the second pending replace fails", [this]()
	{
		FSKKBRecordFileOps RecordOps;
		RecordOps.Replace = [RecordCalls = 0](const FString& RecordFrom, const FString& RecordTo) mutable
		{
			return ++RecordCalls != 2 && IFileManager::Get().Move(*RecordTo, *RecordFrom, true, false, false, true);
		};
		Start(RecordOps);
		Probe();
		RecordClient->Submit(50, 3);
		const FString RecordId = Field(Body(1), TEXT("request_id"));
		const TCHAR* RecordProblem = TEXT("not saved; lost if the game closes before the upload");
		AddExpectedErrorPlain(RecordProblem, EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordNow = 15;
		RecordClient->Tick();
		CheckLog(RecordCapture, RecordProblem);
		const FString RecordCode = RecordClient->GetLastRecord().PlayCode;
		CheckCode(RecordCode);
		Probe(30);
		if (!Requests(4)) return;
		TestEqualSensitive(TEXT("code from memory"), Field(Body(3), TEXT("player_id")), RecordCode);
		RecordHttp->Complete(3, Success(RecordCode));
		TestFalse(TEXT("no pending"), IFileManager::Get().FileExists(*Path(RecordId)));
		TestFalse(TEXT("no orphan"), IFileManager::Get().FileExists(*(Path(RecordId) + TEXT(".tmp"))));
	});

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
		AddExpectedErrorPlain(TEXT("Cannot save upload attempt"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(1, FRecordFake::TimedOut());
		CheckLog(RecordCapture, TEXT("Cannot save upload attempt"), ELogVerbosity::Warning);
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
}

#endif
