#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Record/SKKBRecordQueue.h"
#include "Record/SKKBRecordTypes.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

BEGIN_DEFINE_SPEC(FSKKBRecordQueueSpec, "SKKB.Record.Queue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FString RecordTestRoot;

	FString RecordPath(const ESKKBRecordEnvironment RecordEnvironment, const TCHAR* RecordFolder,
		const FString& RecordFileName) const
	{
		return FPaths::Combine(RecordTestRoot, LexToString(RecordEnvironment), RecordFolder, RecordFileName);
	}

	FString RecordPendingPath(const FString& RecordRequestId,
		const ESKKBRecordEnvironment RecordEnvironment = ESKKBRecordEnvironment::Dev) const
	{
		return RecordPath(RecordEnvironment, TEXT("pending"), RecordRequestId + TEXT(".json"));
	}

	FString RecordDroppedPath(const FString& RecordRequestId,
		const ESKKBRecordEnvironment RecordEnvironment = ESKKBRecordEnvironment::Dev) const
	{
		return RecordPath(RecordEnvironment, TEXT("dropped"), RecordRequestId + TEXT(".json"));
	}

	FString RecordIssuedCodesPath(
		const ESKKBRecordEnvironment RecordEnvironment = ESKKBRecordEnvironment::Dev) const
	{
		return FPaths::Combine(RecordTestRoot, LexToString(RecordEnvironment), TEXT("issued-codes.txt"));
	}

	FSKKBPlayData RecordMakePlay(const FString& RecordRequestId, const FDateTime& RecordCreatedUtc) const
	{
		FSKKBPlayData RecordPlay;
		RecordPlay.RequestId = RecordRequestId;
		RecordPlay.Environment = ESKKBRecordEnvironment::Dev;
		RecordPlay.State = ESKKBPlayState::Submitting;
		RecordPlay.Score = 1234;
		RecordPlay.MaxCombo = 56;
		RecordPlay.PlayedAtUtc = FDateTime(2026, 7, 2, 12, 0, 0, 123);
		RecordPlay.CreatedUtc = RecordCreatedUtc;
		RecordPlay.Attempts = 0;
		return RecordPlay;
	}

	bool RecordWriteFile(const FString& RecordFilePath, const FString& RecordText) const
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(RecordFilePath), true);
		return FFileHelper::SaveStringToFile(RecordText, *RecordFilePath,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	FString RecordReadFile(const FString& RecordFilePath) const
	{
		FString RecordText;
		FFileHelper::LoadFileToString(RecordText, *RecordFilePath);
		return RecordText;
	}

	TSharedPtr<FJsonObject> RecordParseJsonFile(const FString& RecordFilePath) const
	{
		FString RecordText;
		if (!FFileHelper::LoadFileToString(RecordText, *RecordFilePath))
		{
			return nullptr;
		}
		TSharedPtr<FJsonObject> RecordObject;
		const TSharedRef<TJsonReader<TCHAR>> RecordReader = TJsonReaderFactory<TCHAR>::Create(RecordText);
		if (!FJsonSerializer::Deserialize(RecordReader, RecordObject))
		{
			return nullptr;
		}
		return RecordObject;
	}

	/** A queue file built field by field; PlayerId is omitted when empty. Score args are raw JSON. */
	FString RecordQueueJson(const FString& RecordRequestId, const FString& RecordEnv = TEXT("dev"),
		const FString& RecordState = TEXT("submitting"), const FString& RecordPlayerId = FString(),
		const FString& RecordDatetime = TEXT("2026-07-02T12:00:00.123Z"),
		const FString& RecordCreatedUtc = TEXT("2026-07-02T12:00:00.123Z"),
		const TCHAR* RecordScoreJson = TEXT("100"), const TCHAR* RecordMaxComboJson = TEXT("10")) const
	{
		FString RecordJson;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> RecordWriter =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&RecordJson);
		RecordWriter->WriteObjectStart();
		RecordWriter->WriteValue(TEXT("request_id"), RecordRequestId);
		RecordWriter->WriteValue(TEXT("env"), RecordEnv);
		RecordWriter->WriteValue(TEXT("state"), RecordState);
		if (!RecordPlayerId.IsEmpty())
		{
			RecordWriter->WriteValue(TEXT("player_id"), RecordPlayerId);
		}
		RecordWriter->WriteRawJSONValue(TEXT("score"), RecordScoreJson);
		RecordWriter->WriteRawJSONValue(TEXT("max_combo"), RecordMaxComboJson);
		RecordWriter->WriteValue(TEXT("datetime"), RecordDatetime);
		RecordWriter->WriteValue(TEXT("created_utc"), RecordCreatedUtc);
		RecordWriter->WriteValue(TEXT("attempts"), 0);
		RecordWriter->WriteValue(TEXT("last_error"), FString());
		RecordWriter->WriteObjectEnd();
		RecordWriter->Close();
		return RecordJson;
	}

END_DEFINE_SPEC(FSKKBRecordQueueSpec)

void FSKKBRecordQueueSpec::Define()
{
	BeforeEach([this]()
	{
		RecordTestRoot = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("RecordQueueTest"),
			FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower));
	});

	AfterEach([this]()
	{
		if (!RecordTestRoot.IsEmpty())
		{
			IFileManager::Get().DeleteDirectory(*RecordTestRoot, false, true);
		}
	});

	It("loads pending plays oldest first", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordIdEarly = TEXT("00000000-0000-0000-0000-0000000000c0");
		const FString RecordIdLate = TEXT("00000000-0000-0000-0000-0000000000b0");
		const FString RecordIdTieA = TEXT("00000000-0000-0000-0000-0000000000a0");
		const FString RecordIdTieB = TEXT("00000000-0000-0000-0000-0000000000a1");
		const FDateTime RecordTimeEarly(2026, 7, 2, 12, 0, 0, 100);
		const FDateTime RecordTimeLate(2026, 7, 2, 12, 0, 0, 200);
		const FDateTime RecordTimeTie(2026, 7, 2, 12, 0, 0, 300);

		FSKKBPlayData RecordLate = RecordMakePlay(RecordIdLate, RecordTimeLate);
		RecordLate.State = ESKKBPlayState::Queued;
		RecordLate.PlayerId = TEXT("Y2A3B4");
		RecordLate.Attempts = 3;
		RecordLate.LastError = TEXT("previous timeout");
		TestTrue(TEXT("the late play saved"), RecordStore.SavePending(RecordLate));
		TestTrue(TEXT("tie b saved"), RecordStore.SavePending(RecordMakePlay(RecordIdTieB, RecordTimeTie)));
		TestTrue(TEXT("the early play saved"), RecordStore.SavePending(RecordMakePlay(RecordIdEarly, RecordTimeEarly)));
		TestTrue(TEXT("tie a saved"), RecordStore.SavePending(RecordMakePlay(RecordIdTieA, RecordTimeTie)));

		const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
		if (!TestEqual(TEXT("four plays"), RecordLoaded.Num(), 4))
		{
			return;
		}
		TestEqualSensitive(TEXT("oldest first"), RecordLoaded[0].RequestId, RecordIdEarly);
		TestEqualSensitive(TEXT("then the late play"), RecordLoaded[1].RequestId, RecordIdLate);
		TestEqualSensitive(TEXT("a tie sorts by request_id: a0"), RecordLoaded[2].RequestId, RecordIdTieA);
		TestEqualSensitive(TEXT("a tie sorts by request_id: a1"), RecordLoaded[3].RequestId, RecordIdTieB);

		const FSKKBPlayData& RecordReloaded = RecordLoaded[1];
		TestEqual(TEXT("state"), static_cast<int32>(RecordReloaded.State),
			static_cast<int32>(ESKKBPlayState::Queued));
		TestEqual(TEXT("env"), static_cast<int32>(RecordReloaded.Environment),
			static_cast<int32>(ESKKBRecordEnvironment::Dev));
		TestEqualSensitive(TEXT("player_id"), RecordReloaded.PlayerId, FString(TEXT("Y2A3B4")));
		TestEqual(TEXT("score"), RecordReloaded.Score, 1234);
		TestEqual(TEXT("max_combo"), RecordReloaded.MaxCombo, 56);
		TestTrue(TEXT("datetime"), RecordReloaded.PlayedAtUtc == FDateTime(2026, 7, 2, 12, 0, 0, 123));
		TestTrue(TEXT("created_utc"), RecordReloaded.CreatedUtc == RecordTimeLate);
		TestEqual(TEXT("attempts"), RecordReloaded.Attempts, 3);
		TestEqualSensitive(TEXT("last_error"), RecordReloaded.LastError, FString(TEXT("previous timeout")));
	});

	It("writes UTF-8 without a BOM", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000101");
		FSKKBPlayData RecordPlay = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		RecordPlay.LastError = TEXT("\u63A5\u7D9A\u5931\u6557");
		TestTrue(TEXT("saved"), RecordStore.SavePending(RecordPlay));

		TArray<uint8> RecordBytes;
		TestTrue(TEXT("the file read for the BOM check"),
			FFileHelper::LoadFileToArray(RecordBytes, *RecordPendingPath(RecordId)));
		if (RecordBytes.Num() > 0)
		{
			TestEqual(TEXT("the first byte is {"), static_cast<int32>(RecordBytes[0]), static_cast<int32>('{'));
		}
		else
		{
			AddError(TEXT("the queue file is empty"));
		}

		const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
		if (TestEqual(TEXT("one play"), RecordLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the Japanese last_error round-trips"), RecordLoaded[0].LastError,
				FString(TEXT("\u63A5\u7D9A\u5931\u6557")));
		}
	});

	It("removes a pending play", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordIdKeep = TEXT("00000000-0000-0000-0000-000000000201");
		const FString RecordIdRemove = TEXT("00000000-0000-0000-0000-000000000202");
		TestTrue(TEXT("keep saved"), RecordStore.SavePending(RecordMakePlay(RecordIdKeep, FDateTime(2026, 7, 2, 12, 0, 0, 100))));
		TestTrue(TEXT("remove saved"), RecordStore.SavePending(RecordMakePlay(RecordIdRemove, FDateTime(2026, 7, 2, 12, 0, 0, 200))));

		TestTrue(TEXT("removed"), RecordStore.RemovePending(RecordIdRemove));
		TestFalse(TEXT("the pending file is gone"), IFileManager::Get().FileExists(*RecordPendingPath(RecordIdRemove)));

		const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
		if (TestEqual(TEXT("one play is left"), RecordLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the other play"), RecordLoaded[0].RequestId, RecordIdKeep);
		}
	});

	It("moves a rejected play to dropped", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000301");
		FSKKBPlayData RecordPlay = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		RecordPlay.State = ESKKBPlayState::Queued;
		RecordPlay.PlayerId = TEXT("X2A3B4");
		TestTrue(TEXT("saved"), RecordStore.SavePending(RecordPlay));

		TestTrue(TEXT("moved"), RecordStore.MoveToDropped(RecordPlay, TEXT("player code already used")));
		TestFalse(TEXT("the pending file is gone"), IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));
		TestTrue(TEXT("the dropped file is there"), IFileManager::Get().FileExists(*RecordDroppedPath(RecordId)));

		const TSharedPtr<FJsonObject> RecordDropped = RecordParseJsonFile(RecordDroppedPath(RecordId));
		if (TestNotNull(TEXT("the dropped file parses"), RecordDropped.Get()))
		{
			FString RecordServerError;
			TestTrue(TEXT("server_error is there"),
				RecordDropped->TryGetStringField(TEXT("server_error"), RecordServerError));
			TestEqualSensitive(TEXT("server_error"), RecordServerError, FString(TEXT("player code already used")));
			FString RecordDroppedUtcText;
			FDateTime RecordDroppedUtc;
			TestTrue(TEXT("dropped_utc is there"),
				RecordDropped->TryGetStringField(TEXT("dropped_utc"), RecordDroppedUtcText));
			TestTrue(TEXT("dropped_utc is ISO 8601"), FDateTime::ParseIso8601(*RecordDroppedUtcText, RecordDroppedUtc));
			FString RecordStateText;
			TestTrue(TEXT("state is there"), RecordDropped->TryGetStringField(TEXT("state"), RecordStateText));
			TestEqualSensitive(TEXT("state is still queued"), RecordStateText, FString(TEXT("queued")));
		}
		TestEqual(TEXT("the queue is empty"), RecordStore.LoadPending().Num(), 0);
	});

	It("keeps the pending file when the delete fails, and recovers it later", [this]()
	{
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000401");
		FSKKBPlayData RecordPlay = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		RecordPlay.State = ESKKBPlayState::Queued;
		RecordPlay.PlayerId = TEXT("X2A3B4");

		FSKKBRecordFileOps RecordOps;
		RecordOps.Delete = [](const FString&) { return false; };
		FSKKBRecordQueue RecordFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		TestTrue(TEXT("saved"), RecordFailingStore.SavePending(RecordPlay));
		TestTrue(TEXT("the dropped file was written"), RecordFailingStore.MoveToDropped(RecordPlay, TEXT("rejected")));
		TestTrue(TEXT("the dropped file is there"), IFileManager::Get().FileExists(*RecordDroppedPath(RecordId)));
		TestTrue(TEXT("the pending file is still there"), IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));

		FSKKBRecordQueue RecordRecoverStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		TestEqual(TEXT("a play that is already dropped is not returned"), RecordRecoverStore.LoadPending().Num(), 0);
		TestFalse(TEXT("the pending file is removed on load"),
			IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));
	});

	It("keeps the old file when the replace fails", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000501");
		FSKKBPlayData RecordOriginal = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		TestTrue(TEXT("the original saved"), RecordStore.SavePending(RecordOriginal));
		const FString RecordOriginalText = RecordReadFile(RecordPendingPath(RecordId));

		FSKKBRecordFileOps RecordOps;
		RecordOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		FSKKBPlayData RecordChanged = RecordOriginal;
		RecordChanged.State = ESKKBPlayState::Queued;
		RecordChanged.PlayerId = TEXT("X2A3B4");
		RecordChanged.Score = 999;
		TestFalse(TEXT("the second save fails"), RecordFailingStore.SavePending(RecordChanged));

		TestEqualSensitive(TEXT("the old file is unchanged"), RecordReadFile(RecordPendingPath(RecordId)), RecordOriginalText);
		// The temp must survive a failed replace: on a platform whose move is not atomic the final file can be gone.
		TestTrue(TEXT("the tmp is kept"), IFileManager::Get().FileExists(*(RecordPendingPath(RecordId) + TEXT(".tmp"))));

		FSKKBRecordQueue RecordReadStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const TArray<FSKKBPlayData> RecordLoaded = RecordReadStore.LoadPending();
		if (TestEqual(TEXT("the old play loads"), RecordLoaded.Num(), 1))
		{
			TestEqual(TEXT("the old score"), RecordLoaded[0].Score, 1234);
			TestEqual(TEXT("the old state"), static_cast<int32>(RecordLoaded[0].State),
				static_cast<int32>(ESKKBPlayState::Submitting));
		}
		TestFalse(TEXT("the stale tmp is deleted next to its json"),
			IFileManager::Get().FileExists(*(RecordPendingPath(RecordId) + TEXT(".tmp"))));
	});

	It("promotes a lone tmp file", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000601");
		TestTrue(TEXT("saved"), RecordStore.SavePending(RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123))));
		const FString RecordJsonPath = RecordPendingPath(RecordId);
		const FString RecordTempPath = RecordJsonPath + TEXT(".tmp");
		TestTrue(TEXT("the json was renamed to tmp"), IFileManager::Get().Move(*RecordTempPath, *RecordJsonPath));

		const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
		if (TestEqual(TEXT("one play"), RecordLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the id"), RecordLoaded[0].RequestId, RecordId);
		}
		TestTrue(TEXT("the json now exists"), IFileManager::Get().FileExists(*RecordJsonPath));
		TestFalse(TEXT("the tmp is gone"), IFileManager::Get().FileExists(*RecordTempPath));
	});

	It("drops a tmp file next to its json", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000701");
		FSKKBPlayData RecordPlay = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		RecordPlay.Score = 1234;
		TestTrue(TEXT("saved"), RecordStore.SavePending(RecordPlay));
		const FString RecordTempPath = RecordPendingPath(RecordId) + TEXT(".tmp");
		TestTrue(TEXT("a different valid tmp was written"), RecordWriteFile(RecordTempPath,
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("submitting"), FString(), TEXT("2026-07-02T12:00:00.123Z"),
				TEXT("2026-07-02T12:00:00.123Z"), TEXT("999"), TEXT("56"))));

		const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
		if (TestEqual(TEXT("one play"), RecordLoaded.Num(), 1))
		{
			TestEqual(TEXT("the json content wins"), RecordLoaded[0].Score, 1234);
		}
		TestFalse(TEXT("the tmp is gone"), IFileManager::Get().FileExists(*RecordTempPath));
		TestTrue(TEXT("the json is still there"), IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));
	});

	It("skips bad files with one error each and keeps them", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordIdGood = TEXT("10000000-0000-0000-0000-000000000001");
		TestTrue(TEXT("the good play saved"),
			RecordStore.SavePending(RecordMakePlay(RecordIdGood, FDateTime(2026, 7, 2, 12, 0, 0, 100))));

		const FString RecordIdBadJson = TEXT("10000000-0000-0000-0000-000000000002");
		TestTrue(TEXT("the bad JSON was written"), RecordWriteFile(RecordPendingPath(RecordIdBadJson), TEXT("{not json")));

		const FString RecordIdEmpty = TEXT("10000000-0000-0000-0000-000000000003");
		TestTrue(TEXT("the empty request_id was written"),
			RecordWriteFile(RecordPendingPath(RecordIdEmpty), RecordQueueJson(TEXT(""))));

		const FString RecordIdMismatch = TEXT("10000000-0000-0000-0000-000000000004");
		TestTrue(TEXT("the mismatched request_id was written"), RecordWriteFile(RecordPendingPath(RecordIdMismatch),
			RecordQueueJson(TEXT("10000000-0000-0000-0000-0000000000ff"))));

		const FString RecordIdEnv = TEXT("10000000-0000-0000-0000-000000000005");
		TestTrue(TEXT("the prod env was written"),
			RecordWriteFile(RecordPendingPath(RecordIdEnv), RecordQueueJson(RecordIdEnv, TEXT("prod"))));

		const FString RecordIdDate = TEXT("10000000-0000-0000-0000-000000000006");
		TestTrue(TEXT("the bad date was written"), RecordWriteFile(RecordPendingPath(RecordIdDate),
			RecordQueueJson(RecordIdDate, TEXT("dev"), TEXT("submitting"), FString(), TEXT("not-a-date"))));

		const FString RecordIdCode = TEXT("10000000-0000-0000-0000-000000000007");
		TestTrue(TEXT("the invalid code was written"), RecordWriteFile(RecordPendingPath(RecordIdCode),
			RecordQueueJson(RecordIdCode, TEXT("dev"), TEXT("queued"), TEXT("A2B3C4"))));

		const FString RecordIdPlayer = TEXT("10000000-0000-0000-0000-000000000008");
		TestTrue(TEXT("the submitting play with a code was written"), RecordWriteFile(RecordPendingPath(RecordIdPlayer),
			RecordQueueJson(RecordIdPlayer, TEXT("dev"), TEXT("submitting"), TEXT("X2A3B4"))));

		const FString RecordIdScoreString = TEXT("10000000-0000-0000-0000-000000000009");
		TestTrue(TEXT("the string score was written"), RecordWriteFile(RecordPendingPath(RecordIdScoreString),
			RecordQueueJson(RecordIdScoreString, TEXT("dev"), TEXT("submitting"), FString(),
				TEXT("2026-07-02T12:00:00.123Z"), TEXT("2026-07-02T12:00:00.123Z"), TEXT("\"50\""), TEXT("10"))));

		const FString RecordIdScoreBool = TEXT("10000000-0000-0000-0000-00000000000a");
		TestTrue(TEXT("the boolean score was written"), RecordWriteFile(RecordPendingPath(RecordIdScoreBool),
			RecordQueueJson(RecordIdScoreBool, TEXT("dev"), TEXT("submitting"), FString(),
				TEXT("2026-07-02T12:00:00.123Z"), TEXT("2026-07-02T12:00:00.123Z"), TEXT("true"), TEXT("10"))));

		const FString RecordIdScoreDecimal = TEXT("10000000-0000-0000-0000-00000000000b");
		TestTrue(TEXT("the decimal score was written"), RecordWriteFile(RecordPendingPath(RecordIdScoreDecimal),
			RecordQueueJson(RecordIdScoreDecimal, TEXT("dev"), TEXT("submitting"), FString(),
				TEXT("2026-07-02T12:00:00.123Z"), TEXT("2026-07-02T12:00:00.123Z"), TEXT("50.5"), TEXT("10"))));

		const FString RecordIdMaxComboExponent = TEXT("10000000-0000-0000-0000-00000000000c");
		TestTrue(TEXT("the exponent max_combo was written"), RecordWriteFile(RecordPendingPath(RecordIdMaxComboExponent),
			RecordQueueJson(RecordIdMaxComboExponent, TEXT("dev"), TEXT("submitting"), FString(),
				TEXT("2026-07-02T12:00:00.123Z"), TEXT("2026-07-02T12:00:00.123Z"), TEXT("100"), TEXT("5e1"))));

		// Eleven bad files, one Error each. The declaration only pins the count and the levels cannot be told
		// apart there; the capture asserts both the count and the level.
		AddExpectedErrorPlain(TEXT("Skipping invalid queue file"), EAutomationExpectedErrorFlags::Contains, 11);
		{
			FSKKBRecordLogCapture RecordCapture;
			const TArray<FSKKBPlayData> RecordLoaded = RecordStore.LoadPending();
			if (TestEqual(TEXT("only the good file is returned"), RecordLoaded.Num(), 1))
			{
				TestEqualSensitive(TEXT("the good id"), RecordLoaded[0].RequestId, RecordIdGood);
			}
			TestEqual(TEXT("eleven errors"),
				RecordCapture.Count(ELogVerbosity::Error, TEXT("Skipping invalid queue file")), 11);
			TestEqual(TEXT("no warnings"),
				RecordCapture.Count(ELogVerbosity::Warning, TEXT("Skipping invalid queue file")), 0);
			TestEqual(TEXT("one error for the bad JSON"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdBadJson + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the empty request_id"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdEmpty + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the mismatched request_id"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdMismatch + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the wrong env"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdEnv + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the bad date"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdDate + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the invalid code"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdCode + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the submitting play with a code"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdPlayer + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the string score"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdScoreString + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the boolean score"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdScoreBool + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the decimal score"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdScoreDecimal + TEXT(".json"))), 1);
			TestEqual(TEXT("one error for the exponent max_combo"),
				RecordCapture.Count(ELogVerbosity::Error, *(RecordIdMaxComboExponent + TEXT(".json"))), 1);
		}

		TArray<FString> RecordBadPaths;
		RecordBadPaths.Add(RecordPendingPath(RecordIdBadJson));
		RecordBadPaths.Add(RecordPendingPath(RecordIdEmpty));
		RecordBadPaths.Add(RecordPendingPath(RecordIdMismatch));
		RecordBadPaths.Add(RecordPendingPath(RecordIdEnv));
		RecordBadPaths.Add(RecordPendingPath(RecordIdDate));
		RecordBadPaths.Add(RecordPendingPath(RecordIdCode));
		RecordBadPaths.Add(RecordPendingPath(RecordIdPlayer));
		RecordBadPaths.Add(RecordPendingPath(RecordIdScoreString));
		RecordBadPaths.Add(RecordPendingPath(RecordIdScoreBool));
		RecordBadPaths.Add(RecordPendingPath(RecordIdScoreDecimal));
		RecordBadPaths.Add(RecordPendingPath(RecordIdMaxComboExponent));
		for (const FString& RecordBadPath : RecordBadPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is kept"), *FPaths::GetCleanFilename(RecordBadPath)),
				IFileManager::Get().FileExists(*RecordBadPath));
		}
	});

	It("deletes a done file without returning it", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000801");
		TestTrue(TEXT("the done file was written"), RecordWriteFile(RecordPendingPath(RecordId),
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("done"), TEXT("Y2A3B4"))));

		TestEqual(TEXT("a done play is not returned"), RecordStore.LoadPending().Num(), 0);
		TestFalse(TEXT("the done file is deleted"), IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));
	});

	It("loads issued codes from the history and the queue", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		TestTrue(TEXT("the first code appended"), RecordStore.AppendIssuedCode(TEXT("X2A3B4")));
		TestTrue(TEXT("the second code appended"), RecordStore.AppendIssuedCode(TEXT("Y9Z8W7")));

		const FString RecordIdQueued = TEXT("00000000-0000-0000-0000-000000000901");
		FSKKBPlayData RecordQueued = RecordMakePlay(RecordIdQueued, FDateTime(2026, 7, 2, 12, 0, 0, 100));
		RecordQueued.State = ESKKBPlayState::Queued;
		RecordQueued.PlayerId = TEXT("X2C3D4");
		TestTrue(TEXT("the queued play saved"), RecordStore.SavePending(RecordQueued));

		const FString RecordIdDropped = TEXT("00000000-0000-0000-0000-000000000902");
		FSKKBPlayData RecordDropped = RecordMakePlay(RecordIdDropped, FDateTime(2026, 7, 2, 12, 0, 0, 200));
		RecordDropped.State = ESKKBPlayState::Queued;
		RecordDropped.PlayerId = TEXT("Y2E3F4");
		TestTrue(TEXT("the dropped play saved"), RecordStore.SavePending(RecordDropped));
		TestTrue(TEXT("the dropped play moved"), RecordStore.MoveToDropped(RecordDropped, TEXT("rejected")));

		const TSet<FString> RecordCodes = RecordStore.LoadIssuedCodes();
		TestTrue(TEXT("the first history code"), RecordCodes.Contains(TEXT("X2A3B4")));
		TestTrue(TEXT("the second history code"), RecordCodes.Contains(TEXT("Y9Z8W7")));
		TestTrue(TEXT("the queued code"), RecordCodes.Contains(TEXT("X2C3D4")));
		TestTrue(TEXT("the dropped code"), RecordCodes.Contains(TEXT("Y2E3F4")));
		TestEqual(TEXT("four codes"), RecordCodes.Num(), 4);
	});

	It("keeps dev and prod apart", [this]()
	{
		FSKKBRecordQueue RecordDevStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		FSKKBRecordQueue RecordProdStore(RecordTestRoot, ESKKBRecordEnvironment::Prod);
		const FString RecordIdDev = TEXT("00000000-0000-0000-0000-000000000a01");
		const FString RecordIdProd = TEXT("00000000-0000-0000-0000-000000000a02");

		FSKKBPlayData RecordDevPlay = RecordMakePlay(RecordIdDev, FDateTime(2026, 7, 2, 12, 0, 0, 100));
		RecordDevPlay.State = ESKKBPlayState::Queued;
		RecordDevPlay.PlayerId = TEXT("X2A3B4");
		FSKKBPlayData RecordProdPlay = RecordMakePlay(RecordIdProd, FDateTime(2026, 7, 2, 12, 0, 0, 200));
		RecordProdPlay.Environment = ESKKBRecordEnvironment::Prod;
		RecordProdPlay.State = ESKKBPlayState::Queued;
		RecordProdPlay.PlayerId = TEXT("Y2A3B4");
		TestTrue(TEXT("the dev play saved"), RecordDevStore.SavePending(RecordDevPlay));
		TestTrue(TEXT("the prod play saved"), RecordProdStore.SavePending(RecordProdPlay));

		const TArray<FSKKBPlayData> RecordDevLoaded = RecordDevStore.LoadPending();
		if (TestEqual(TEXT("the dev queue has one play"), RecordDevLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the dev id"), RecordDevLoaded[0].RequestId, RecordIdDev);
		}
		const TArray<FSKKBPlayData> RecordProdLoaded = RecordProdStore.LoadPending();
		if (TestEqual(TEXT("the prod queue has one play"), RecordProdLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the prod id"), RecordProdLoaded[0].RequestId, RecordIdProd);
		}
		TestFalse(TEXT("prod does not see the dev code"), RecordProdStore.LoadIssuedCodes().Contains(TEXT("X2A3B4")));
		TestFalse(TEXT("dev does not see the prod code"), RecordDevStore.LoadIssuedCodes().Contains(TEXT("Y2A3B4")));
	});

	It("retires a done marker and its stale temp together", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000b01");
		TestTrue(TEXT("the done marker was written"), RecordWriteFile(RecordPendingPath(RecordId),
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("done"), TEXT("Y2A3B4"))));
		const FString RecordTempPath = RecordPendingPath(RecordId) + TEXT(".tmp");
		TestTrue(TEXT("the stale temp was written"), RecordWriteFile(RecordTempPath,
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("submitting"))));

		// The stale submitting temp must not become an orphan that a later load promotes.
		TestEqual(TEXT("nothing is returned"), RecordStore.LoadPending().Num(), 0);
		TestFalse(TEXT("the marker is gone"), IFileManager::Get().FileExists(*RecordPendingPath(RecordId)));
		TestFalse(TEXT("the stale temp is gone"), IFileManager::Get().FileExists(*RecordTempPath));
	});

	It("keeps a done marker while its stale temp cannot be deleted", [this]()
	{
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000b02");
		const FString RecordMarkerPath = RecordPendingPath(RecordId);
		const FString RecordTempPath = RecordMarkerPath + TEXT(".tmp");
		TestTrue(TEXT("the done marker was written"), RecordWriteFile(RecordMarkerPath,
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("done"), TEXT("Y2A3B4"))));
		TestTrue(TEXT("the stale temp was written"), RecordWriteFile(RecordTempPath,
			RecordQueueJson(RecordId, TEXT("dev"), TEXT("submitting"))));

		FSKKBRecordFileOps RecordOps;
		RecordOps.Delete = [RecordTempPath](const FString& RecordPath)
		{
			return RecordPath != RecordTempPath;
		};
		FSKKBRecordQueue RecordFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		TestEqual(TEXT("nothing is returned while the temp cannot be deleted"),
			RecordFailingStore.LoadPending().Num(), 0);
		TestTrue(TEXT("the marker is kept"), IFileManager::Get().FileExists(*RecordMarkerPath));
		TestTrue(TEXT("the temp is kept"), IFileManager::Get().FileExists(*RecordTempPath));

		// Once the temp can be deleted, the marker goes with it and the play is still not returned.
		FSKKBRecordQueue RecordRecoverStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		TestEqual(TEXT("still nothing returned"), RecordRecoverStore.LoadPending().Num(), 0);
		TestFalse(TEXT("the marker is gone now"), IFileManager::Get().FileExists(*RecordMarkerPath));
		TestFalse(TEXT("the temp is gone now"), IFileManager::Get().FileExists(*RecordTempPath));
	});

	It("defers a play whose temp promotion failed and returns it on retry", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000b03");
		TestTrue(TEXT("saved"),
			RecordStore.SavePending(RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123))));
		const FString RecordJsonPath = RecordPendingPath(RecordId);
		const FString RecordTempPath = RecordJsonPath + TEXT(".tmp");
		TestTrue(TEXT("the json was renamed to tmp"), IFileManager::Get().Move(*RecordTempPath, *RecordJsonPath));

		FSKKBRecordFileOps RecordOps;
		RecordOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		TestEqual(TEXT("not returned while the promotion fails"), RecordFailingStore.LoadPending().Num(), 0);
		TestTrue(TEXT("the temp is kept"), IFileManager::Get().FileExists(*RecordTempPath));
		TestFalse(TEXT("there is no json yet"), IFileManager::Get().FileExists(*RecordJsonPath));

		FSKKBRecordQueue RecordRetryStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const TArray<FSKKBPlayData> RecordLoaded = RecordRetryStore.LoadPending();
		if (TestEqual(TEXT("the retry returns the play"), RecordLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the id"), RecordLoaded[0].RequestId, RecordId);
		}
		TestTrue(TEXT("the json exists after the retry"), IFileManager::Get().FileExists(*RecordJsonPath));
		TestFalse(TEXT("the temp is gone after the retry"), IFileManager::Get().FileExists(*RecordTempPath));
	});

	It("a removal or save after a failed promotion retires the recovery temp", [this]()
	{
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const FString RecordIdRemove = TEXT("00000000-0000-0000-0000-000000000b04");
		TestTrue(TEXT("the play to remove saved"), RecordStore.SavePending(
			RecordMakePlay(RecordIdRemove, FDateTime(2026, 7, 2, 12, 0, 0, 100))));
		const FString RecordRemoveJsonPath = RecordPendingPath(RecordIdRemove);
		const FString RecordRemoveTempPath = RecordRemoveJsonPath + TEXT(".tmp");
		TestTrue(TEXT("the json was renamed to tmp"),
			IFileManager::Get().Move(*RecordRemoveTempPath, *RecordRemoveJsonPath));

		FSKKBRecordFileOps RecordRemoveOps;
		RecordRemoveOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordRemoveFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev,
			MoveTemp(RecordRemoveOps));
		TestEqual(TEXT("not returned while the promotion fails"), RecordRemoveFailingStore.LoadPending().Num(), 0);

		FSKKBRecordQueue RecordRemovalStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		TestTrue(TEXT("the removal succeeds"), RecordRemovalStore.RemovePending(RecordIdRemove));
		TestFalse(TEXT("the recovery temp is retired"), IFileManager::Get().FileExists(*RecordRemoveTempPath));
		TestEqual(TEXT("nothing is left to load"), RecordRemovalStore.LoadPending().Num(), 0);

		const FString RecordIdSave = TEXT("00000000-0000-0000-0000-000000000b05");
		TestTrue(TEXT("the play to save again saved"), RecordStore.SavePending(
			RecordMakePlay(RecordIdSave, FDateTime(2026, 7, 2, 12, 0, 0, 200))));
		const FString RecordSaveJsonPath = RecordPendingPath(RecordIdSave);
		const FString RecordSaveTempPath = RecordSaveJsonPath + TEXT(".tmp");
		TestTrue(TEXT("the second json was renamed to tmp"),
			IFileManager::Get().Move(*RecordSaveTempPath, *RecordSaveJsonPath));

		FSKKBRecordFileOps RecordSaveOps;
		RecordSaveOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordSaveFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordSaveOps));
		TestEqual(TEXT("not returned while the promotion fails again"),
			RecordSaveFailingStore.LoadPending().Num(), 0);

		FSKKBRecordQueue RecordSaveStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		FSKKBPlayData RecordNewer = RecordMakePlay(RecordIdSave, FDateTime(2026, 7, 2, 12, 0, 0, 200));
		RecordNewer.Score = 300;
		TestTrue(TEXT("the newer save succeeds"), RecordSaveStore.SavePending(RecordNewer));
		const TArray<FSKKBPlayData> RecordLoaded = RecordSaveStore.LoadPending();
		if (TestEqual(TEXT("the newer play loads"), RecordLoaded.Num(), 1))
		{
			TestEqual(TEXT("the newer score"), RecordLoaded[0].Score, 300);
		}
		TestFalse(TEXT("the recovery temp is retired by the save"),
			IFileManager::Get().FileExists(*RecordSaveTempPath));
	});

	It("keeps the temp of a failed save so the next load recovers it", [this]()
	{
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000b06");
		FSKKBRecordFileOps RecordOps;
		RecordOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordFailingStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		FSKKBPlayData RecordPlay = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 123));
		RecordPlay.Score = 777;
		TestFalse(TEXT("the save fails"), RecordFailingStore.SavePending(RecordPlay));
		const FString RecordJsonPath = RecordPendingPath(RecordId);
		const FString RecordTempPath = RecordJsonPath + TEXT(".tmp");
		TestTrue(TEXT("the temp is kept"), IFileManager::Get().FileExists(*RecordTempPath));
		TestFalse(TEXT("there is no json"), IFileManager::Get().FileExists(*RecordJsonPath));

		FSKKBRecordQueue RecordRecoverStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const TArray<FSKKBPlayData> RecordLoaded = RecordRecoverStore.LoadPending();
		if (TestEqual(TEXT("the load recovers the play"), RecordLoaded.Num(), 1))
		{
			TestEqualSensitive(TEXT("the id"), RecordLoaded[0].RequestId, RecordId);
			TestEqual(TEXT("the score"), RecordLoaded[0].Score, 777);
		}
		TestTrue(TEXT("the json exists now"), IFileManager::Get().FileExists(*RecordJsonPath));
		TestFalse(TEXT("the temp is gone now"), IFileManager::Get().FileExists(*RecordTempPath));
	});

	It("rejects a play from another environment before touching disk", [this]()
	{
		FSKKBRecordQueue RecordProdStore(RecordTestRoot, ESKKBRecordEnvironment::Prod);
		const FString RecordIdKeep = TEXT("00000000-0000-0000-0000-000000000b07");
		FSKKBPlayData RecordProdPlay = RecordMakePlay(RecordIdKeep, FDateTime(2026, 7, 2, 12, 0, 0, 100));
		RecordProdPlay.Environment = ESKKBRecordEnvironment::Prod;
		RecordProdPlay.Score = 111;
		TestTrue(TEXT("the matching prod play saved"), RecordProdStore.SavePending(RecordProdPlay));
		const FString RecordProdJsonPath = RecordPendingPath(RecordIdKeep, ESKKBRecordEnvironment::Prod);
		const FString RecordOriginalText = RecordReadFile(RecordProdJsonPath);

		const FString RecordIdRefused = TEXT("00000000-0000-0000-0000-000000000b08");
		FSKKBPlayData RecordDevPlay = RecordMakePlay(RecordIdKeep, FDateTime(2026, 7, 2, 12, 0, 0, 200));
		RecordDevPlay.Score = 999;
		FSKKBPlayData RecordDevDropped = RecordMakePlay(RecordIdRefused, FDateTime(2026, 7, 2, 12, 0, 0, 300));

		AddExpectedErrorPlain(TEXT("Refusing play"), EAutomationExpectedErrorFlags::Contains, 2);
		{
			FSKKBRecordLogCapture RecordCapture;
			TestFalse(TEXT("a dev play is not saved in the prod queue"), RecordProdStore.SavePending(RecordDevPlay));
			TestFalse(TEXT("a dev play is not moved to dropped"),
				RecordProdStore.MoveToDropped(RecordDevDropped, TEXT("rejected")));
			TestEqual(TEXT("two errors"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Refusing play")), 2);
			TestEqual(TEXT("no warnings"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Refusing play")), 0);
		}

		TestEqualSensitive(TEXT("the matching prod file is unchanged"), RecordReadFile(RecordProdJsonPath),
			RecordOriginalText);
		TestFalse(TEXT("the refused pending file was not written"),
			IFileManager::Get().FileExists(*RecordPendingPath(RecordIdRefused, ESKKBRecordEnvironment::Prod)));
		TestFalse(TEXT("the refused dropped file was not written"),
			IFileManager::Get().FileExists(*RecordDroppedPath(RecordIdRefused, ESKKBRecordEnvironment::Prod)));
		TestFalse(TEXT("no temp was left behind"),
			IFileManager::Get().FileExists(*(RecordProdJsonPath + TEXT(".tmp"))));
	});

	It("appends an issued code on a fresh line after a torn tail", [this]()
	{
		const FString RecordCodesPath = RecordIssuedCodesPath();
		TestTrue(TEXT("the torn tail was written"), RecordWriteFile(RecordCodesPath, TEXT("X2A")));
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		TestTrue(TEXT("the code appended"), RecordStore.AppendIssuedCode(TEXT("Y9Z8W7")));

		// Nothing else holds Y9Z8W7, so the history alone must contain it as its own line.
		const TSet<FString> RecordCodes = RecordStore.LoadIssuedCodes();
		TestTrue(TEXT("the new code is a line of its own"), RecordCodes.Contains(TEXT("Y9Z8W7")));
		TestFalse(TEXT("the torn fragment did not swallow it"), RecordCodes.Contains(TEXT("X2AY9Z8W7")));
	});

	It("appends on a fresh line when the history tail cannot be read", [this]()
	{
		const FString RecordCodesPath = RecordIssuedCodesPath();
		TestTrue(TEXT("the torn tail was written"), RecordWriteFile(RecordCodesPath, TEXT("X2A")));

		// The history can be writable while a read is denied; then the tail is unknown.
		FSKKBRecordFileOps RecordOps;
		RecordOps.ReadText = [](const FString&, FString&) { return false; };
		FSKKBRecordQueue RecordStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordOps));
		TestTrue(TEXT("the code appended"), RecordStore.AppendIssuedCode(TEXT("Y9Z8W7")));

		// A separator is written when the tail is unknown; an empty line is harmless to the loader.
		TestEqualSensitive(TEXT("the separator was written"), RecordReadFile(RecordCodesPath),
			FString(TEXT("X2A\nY9Z8W7\n")));
		const TSet<FString> RecordCodes = RecordStore.LoadIssuedCodes();
		TestTrue(TEXT("the new code is a line of its own"), RecordCodes.Contains(TEXT("Y9Z8W7")));
		TestFalse(TEXT("the torn fragment did not swallow it"), RecordCodes.Contains(TEXT("X2AY9Z8W7")));

		// An empty history whose tail cannot be read gets the separator too; the empty line is ignored.
		TestTrue(TEXT("the history was emptied"), RecordWriteFile(RecordCodesPath, FString()));
		TestTrue(TEXT("the second code appended"), RecordStore.AppendIssuedCode(TEXT("X2C3D4")));
		TestTrue(TEXT("the code after an empty line is loaded"),
			RecordStore.LoadIssuedCodes().Contains(TEXT("X2C3D4")));
	});

	It("keeps the recovery temp when a save retry fails during writing", [this]()
	{
		const FString RecordId = TEXT("00000000-0000-0000-0000-000000000b09");
		FSKKBRecordFileOps RecordFirstOps;
		RecordFirstOps.Replace = [](const FString&, const FString&) { return false; };
		FSKKBRecordQueue RecordFirstStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordFirstOps));
		FSKKBPlayData RecordFirst = RecordMakePlay(RecordId, FDateTime(2026, 7, 2, 12, 0, 0, 100));
		RecordFirst.Score = 777;
		TestFalse(TEXT("the first save fails"), RecordFirstStore.SavePending(RecordFirst));
		const FString RecordTempPath = RecordPendingPath(RecordId) + TEXT(".tmp");
		TestTrue(TEXT("the first failed save left a recovery temp"),
			IFileManager::Get().FileExists(*RecordTempPath));

		// The retry truncates whatever it is asked to write and then fails. The first temp must survive.
		FSKKBRecordFileOps RecordRetryOps;
		RecordRetryOps.WriteText = [](const FString& RecordPath, const FString&)
		{
			FFileHelper::SaveStringToFile(FString(), *RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
			return false;
		};
		FSKKBRecordQueue RecordRetryStore(RecordTestRoot, ESKKBRecordEnvironment::Dev, MoveTemp(RecordRetryOps));
		FSKKBPlayData RecordRetry = RecordFirst;
		RecordRetry.Score = 999;
		TestFalse(TEXT("the retry save fails"), RecordRetryStore.SavePending(RecordRetry));
		TestTrue(TEXT("the recovery temp survives the failed retry"),
			IFileManager::Get().FileExists(*RecordTempPath));
		TestFalse(TEXT("no staging file is left behind"),
			IFileManager::Get().FileExists(*(RecordPendingPath(RecordId) + TEXT(".new"))));

		FSKKBRecordQueue RecordRecoverStore(RecordTestRoot, ESKKBRecordEnvironment::Dev);
		const TArray<FSKKBPlayData> RecordLoaded = RecordRecoverStore.LoadPending();
		if (TestEqual(TEXT("the first play is recovered"), RecordLoaded.Num(), 1))
		{
			TestEqual(TEXT("the recovered score is the first one"), RecordLoaded[0].Score, 777);
		}
	});
}

#endif
