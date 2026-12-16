#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Record/SKKBRecordSettings.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "Record/Tests/SKKBRecordTestListener.h"

BEGIN_DEFINE_SPEC(FSKKBRecordSubsystemSpec, "SKKB.Record.Subsystem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FString RecordDir;
	FString RecordFile;

	FSKKBRecordStartup RecordStartup(bool bRecordEditor, int32 RecordCVar) const
	{
		return USKKBRecordSubsystem::MakeStartup(bRecordEditor, RecordCVar, RecordFile, *GetDefault<USKKBRecordSettings>(), TEXT(""));
	}
END_DEFINE_SPEC(FSKKBRecordSubsystemSpec)

void FSKKBRecordSubsystemSpec::Define()
{
	BeforeEach([this]()
	{
		RecordDir = FPaths::Combine(FPaths::AutomationTransientDir(), FGuid::NewGuid().ToString());
		IFileManager::Get().MakeDirectory(*RecordDir, true);
		RecordFile = FPaths::Combine(RecordDir, TEXT("Secrets.ini"));
		TestTrue(TEXT("dummy file"), FFileHelper::SaveStringToFile(
			TEXT("[RecordServer]\nEnvironment=dev\nClientId=dummy-id\nClientSecret=dummy-secret\n"),
			*RecordFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	});

	AfterEach([this]()
	{
		IFileManager::Get().DeleteDirectory(*RecordDir, false, true);
	});

	It("gates editor startup and resolves the configured endpoint and timings", [this]()
	{
		const auto RecordOff = RecordStartup(true, 0);
		TestFalse(TEXT("editor off"), RecordOff.bEnabled);
		TestEqualSensitive(TEXT("gate"), RecordOff.DisabledReason, TEXT("disabled in the editor (skkb.Record.Editor 0)"));
		const auto RecordOn = RecordStartup(true, 1);
		TestTrue(TEXT("editor on"), RecordOn.bEnabled);
		const auto& RecordSettings = *GetDefault<USKKBRecordSettings>();
		const auto& RecordConfig = RecordOn.Config;
		TestEqualSensitive(TEXT("dev"), RecordConfig.Endpoint.BaseUrl, RecordSettings.DevBaseUrl);
		TestEqualSensitive(TEXT("card"), RecordConfig.Endpoint.CardUrlTemplate, RecordSettings.DevCardUrlTemplate);
		TestEqual(TEXT("interval"), RecordConfig.ProbeIntervalS, RecordSettings.ProbeIntervalS);
		TestEqual(TEXT("probe"), RecordConfig.ProbeTimeoutS, RecordSettings.ProbeTimeoutS);
		TestEqual(TEXT("attempt"), RecordConfig.SubmitAttemptTimeoutS, RecordSettings.SubmitAttemptTimeoutS);
		TestEqual(TEXT("retries"), RecordConfig.SubmitRetries, RecordSettings.SubmitRetries);
		TestEqual(TEXT("delay"), RecordConfig.SubmitRetryDelayS, RecordSettings.SubmitRetryDelayS);
		TestEqual(TEXT("deadline"), RecordConfig.SubmitDeadlineS, RecordSettings.SubmitDeadlineS);
		RecordFile += TEXT(".missing");
		const auto RecordMissing = RecordStartup(false, 0);
		TestFalse(TEXT("missing"), RecordMissing.bEnabled);
		TestEqualSensitive(TEXT("reason"), RecordMissing.DisabledReason, TEXT("file not found"));
	});

	It("does no transport work when disabled and answers immediately", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		int32 RecordFactories = 0;
		FSKKBRecordLogCapture RecordCapture;
		RecordSub->StartForTest(RecordStartup(true, 0), [&RecordFactories]() -> TSharedRef<ISKKBRecordTransport>
		{
			++RecordFactories;
			return MakeShared<FSKKBRecordFakeTransport>();
		});
		TestEqual(TEXT("editor notice"), RecordCapture.Count(ELogVerbosity::Display, TEXT("skkb.Record.Editor")), 1);
		TestFalse(TEXT("disabled"), RecordSub->IsEnabled());
		RecordSub->SubmitScore(5, 2);
		RecordSub->BeginPendingRecord();
		TestFalse(TEXT("not pending"), RecordSub->IsPlayRecordPending());
		const auto RecordPlay = RecordSub->GetLastPlayRecord();
		TestTrue(TEXT("disabled record"), RecordPlay.Status == ESKKBPlayRecordStatus::Disabled);
		TestEqual(TEXT("score"), RecordPlay.Score, 5);
		TestEqual(TEXT("combo"), RecordPlay.MaxCombo, 2);
		int32 RecordCalls = 0;
		RecordSub->GetRankingsNative(0, 1, [this, &RecordCalls](bool bRecordOk, const TArray<FSKKBRankingEntry>& RecordEntries)
		{
			++RecordCalls;
			TestFalse(TEXT("failure"), bRecordOk);
			TestTrue(TEXT("empty"), RecordEntries.IsEmpty());
		});
		TestEqual(TEXT("one callback"), RecordCalls, 1);
		RecordSub->ClearLastPlayRecord();
		TestTrue(TEXT("cleared"), RecordSub->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::None);
		TestEqual(TEXT("no transport"), RecordFactories, 0);
		RecordSub->Deinitialize();
	});

	It("uses the injected transport and releases outstanding requests on shutdown", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		auto RecordOn = RecordStartup(true, 1);
		RecordOn.Config.ProbeIntervalS = 0;
		RecordOn.Config.QueueRoot.Reset();
		const auto RecordHttp = MakeShared<FSKKBRecordFakeTransport>();
		FSKKBRecordLogCapture RecordCapture;
		RecordSub->StartForTest(RecordOn, [RecordHttp]() -> TSharedRef<ISKKBRecordTransport> { return RecordHttp; });
		TestEqual(TEXT("startup"), RecordCapture.Count(ELogVerbosity::Display, TEXT("Record server: env=dev url=")), 1);
		TestTrue(TEXT("enabled"), RecordSub->IsEnabled());
		const FString RecordHead = RecordSub->DescribeStatus();
		TestTrue(TEXT("the enabled head has no trailing space"), RecordHead.StartsWith(TEXT("Record server: enabled\n")));
		RecordSub->SubmitScore(5, 2);
		if (TestEqual(TEXT("one request"), RecordHttp->Requests.Num(), 1))
		{
			TestEqualSensitive(TEXT("verb"), RecordHttp->Requests[0].Request.Verb, TEXT("POST"));
			RecordHttp->Complete(0, FSKKBRecordFakeTransport::Json(201, TEXT(R"({"player_id":"X2A3B4","rank":2,"total":3})")));
			TestTrue(TEXT("online"), RecordSub->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::Online);
			const FString RecordStatus = RecordSub->DescribeStatus();
			TestTrue(TEXT("code"), RecordStatus.Contains(TEXT("X2A3B4")));
			TestFalse(TEXT("no credentials"), RecordStatus.Contains(TEXT("dummy-")));
		}
		RecordSub->SubmitScore(6, 2);
		RecordSub->Deinitialize();
		TestEqual(TEXT("cancelled"), RecordHttp->CancelledHandles.Num(), 1);
	});

	It("rejects a negative score or combo at the submit boundary", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		auto* RecordListener = NewObject<USKKBRecordTestListener>(RecordGI);
		RecordSub->OnPlayRecorded.AddDynamic(RecordListener, &USKKBRecordTestListener::HandlePlayRecorded);
		auto RecordOn = RecordStartup(true, 1);
		RecordOn.Config.ProbeIntervalS = 0;
		RecordOn.Config.QueueRoot = FPaths::Combine(RecordDir, TEXT("Queue"));
		IFileManager::Get().MakeDirectory(*RecordOn.Config.QueueRoot, true);
		const auto RecordHttp = MakeShared<FSKKBRecordFakeTransport>();
		RecordSub->StartForTest(RecordOn, [RecordHttp]() -> TSharedRef<ISKKBRecordTransport> { return RecordHttp; });

		AddExpectedErrorPlain(TEXT("Rejecting negative score"), EAutomationExpectedErrorFlags::Contains, 2);
		FSKKBRecordLogCapture RecordCapture;
		RecordSub->SubmitScore(-1, 3);
		RecordSub->SubmitScore(5, -2);
		TestEqual(TEXT("two failures"), RecordListener->Records.Num(), 2);
		for (const FSKKBPlayRecord& RecordPlay : RecordListener->Records)
		{
			TestTrue(TEXT("failed"), RecordPlay.Status == ESKKBPlayRecordStatus::Failed);
		}
		TestEqual(TEXT("two errors"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Rejecting negative score")), 2);
		TestEqual(TEXT("no warnings"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Rejecting negative score")), 0);
		TestEqual(TEXT("no request"), RecordHttp->Requests.Num(), 0);
		TArray<FString> RecordFiles;
		IFileManager::Get().FindFiles(RecordFiles,
			*FPaths::Combine(RecordOn.Config.QueueRoot, TEXT("dev/pending/*")), true, false);
		TestTrue(TEXT("no queue file"), RecordFiles.IsEmpty());
		TestFalse(TEXT("no history"), IFileManager::Get().FileExists(
			*FPaths::Combine(RecordOn.Config.QueueRoot, TEXT("dev/issued-codes.txt"))));
		TestTrue(TEXT("last record failed"), RecordSub->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::Failed);
		RecordSub->Deinitialize();
	});

	It("forwards the client result to OnPlayRecorded", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		auto* RecordListener = NewObject<USKKBRecordTestListener>(RecordGI);
		RecordSub->OnPlayRecorded.AddDynamic(RecordListener, &USKKBRecordTestListener::HandlePlayRecorded);
		auto RecordOn = RecordStartup(true, 1);
		RecordOn.Config.ProbeIntervalS = 0;
		RecordOn.Config.QueueRoot = FPaths::Combine(RecordDir, TEXT("Queue"));
		IFileManager::Get().MakeDirectory(*RecordOn.Config.QueueRoot, true);
		const auto RecordHttp = MakeShared<FSKKBRecordFakeTransport>();
		RecordSub->StartForTest(RecordOn, [RecordHttp]() -> TSharedRef<ISKKBRecordTransport> { return RecordHttp; });

		RecordSub->SubmitScore(5, 2);
		if (!TestEqual(TEXT("one request"), RecordHttp->Requests.Num(), 1))
		{
			RecordSub->Deinitialize();
			return;
		}
		RecordHttp->Complete(0, FSKKBRecordFakeTransport::Json(201,
			TEXT(R"({"player_id":"X2A3B4","rank":2,"total":3})")));
		const FSKKBPlayRecord RecordLast = RecordSub->GetLastPlayRecord();
		TestTrue(TEXT("online"), RecordLast.Status == ESKKBPlayRecordStatus::Online);
		if (TestEqual(TEXT("one event"), RecordListener->Records.Num(), 1))
		{
			const FSKKBPlayRecord& RecordEvent = RecordListener->Records[0];
			TestTrue(TEXT("the event status agrees"), RecordEvent.Status == RecordLast.Status);
			TestEqualSensitive(TEXT("the event code agrees"), RecordEvent.PlayCode, RecordLast.PlayCode);
			TestEqual(TEXT("the event rank agrees"), RecordEvent.Rank, RecordLast.Rank);
			TestEqual(TEXT("the event total agrees"), RecordEvent.Total, RecordLast.Total);
			TestEqual(TEXT("the event score agrees"), RecordEvent.Score, RecordLast.Score);
			TestEqual(TEXT("the event combo agrees"), RecordEvent.MaxCombo, RecordLast.MaxCombo);
			TestEqualSensitive(TEXT("the server code"), RecordEvent.PlayCode, TEXT("X2A3B4"));
			TestEqualSensitive(TEXT("the card url"), RecordEvent.CardUrl, RecordLast.CardUrl);
		}
		RecordSub->Deinitialize();
	});

	It("broadcasts Disabled for a negative score when disabled", [this]()
	{
		auto* RecordGI = NewObject<UGameInstance>();
		auto* RecordSub = NewObject<USKKBRecordSubsystem>(RecordGI);
		auto* RecordListener = NewObject<USKKBRecordTestListener>(RecordGI);
		RecordSub->OnPlayRecorded.AddDynamic(RecordListener, &USKKBRecordTestListener::HandlePlayRecorded);
		FSKKBRecordLogCapture RecordCapture;
		RecordSub->StartForTest(RecordStartup(true, 0), [this]() -> TSharedRef<ISKKBRecordTransport>
		{
			return MakeShared<FSKKBRecordFakeTransport>();
		});
		RecordSub->SubmitScore(-1, -2);
		TestEqual(TEXT("one event"), RecordListener->Records.Num(), 1);
		if (RecordListener->Records.Num() == 1)
		{
			TestTrue(TEXT("disabled"), RecordListener->Records[0].Status == ESKKBPlayRecordStatus::Disabled);
			TestEqual(TEXT("score"), RecordListener->Records[0].Score, -1);
			TestEqual(TEXT("combo"), RecordListener->Records[0].MaxCombo, -2);
		}
		TestEqual(TEXT("no rejection error"),
			RecordCapture.Count(ELogVerbosity::Error, TEXT("Rejecting negative score")), 0);
		RecordSub->Deinitialize();
	});
}

#endif
