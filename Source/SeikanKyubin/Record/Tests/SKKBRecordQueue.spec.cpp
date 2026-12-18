#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Record/SKKBRecordQueue.h"
#include "Record/Tests/SKKBRecordLogCapture.h"

BEGIN_DEFINE_SPEC(FSKKBRecordQueueSpec, "SKKB.Record.Queue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FRecordStore = FSKKBRecordQueue;
	using FRecordResult = ESKKBRetireResult;
	const ESKKBRecordEnvironment RecordEnv = ESKKBRecordEnvironment::Dev;
	FSKKBPlayData RecordPlay;
	FSKKBRecordFileOps RecordOps;
	FString RecordRoot, RecordTrace, RecordWritten, RecordUnreadable, RecordListFailure, RecordAppendedLine;
	int32 RecordStop, RecordDeletes;
	bool bRecordLie, bRecordOmit, bRecordFailWrite, bRecordPartial, bRecordFailHistoryList;

	FString Path(const FString& RecordSuffix, bool bRecordArchive = false) const
	{
		return RecordRoot / (bRecordArchive ? TEXT("dev/dropped") : TEXT("dev/pending")) / (RecordPlay.RequestId + RecordSuffix);
	}

	static bool Write(const FString& RecordPath, const FString& RecordText)
	{
		return FFileHelper::SaveStringToFile(RecordText, *RecordPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	FSKKBPlayData Done() const
	{
		auto RecordDone = RecordPlay;
		RecordDone.State = ESKKBPlayState::Done;
		RecordDone.PlayerId = TEXT("4K7M2P");
		return RecordDone;
	}

	FString Json(const FString& RecordState = TEXT("submitting"), const FString& RecordCode = TEXT("")) const
	{
		return FString::Printf(TEXT(R"({"request_id":"%s","env":"dev","state":"%s","player_id":"%s","score":50,"max_combo":1,"attempts":0,"last_error":"","created_utc":"2026-07-02T12:00:00.000Z","datetime":"2026-07-02T12:00:00.000Z"})"),
			*RecordPlay.RequestId, *RecordState, *RecordCode);
	}

	void Seed(int32 RecordSeq, const FString& RecordText)
	{
		TestTrue(TEXT("seed"), Write(Path(FString::Printf(TEXT(".%d.json"), RecordSeq)), RecordText));
	}

	bool Exists(const FString& RecordSuffix, bool bRecordArchive = false) const
	{
		return IFileManager::Get().FileExists(*Path(RecordSuffix, bRecordArchive));
	}

	template<typename FRecordAction>
	void Logs(const TCHAR* RecordMessage, ELogVerbosity::Type RecordLevel, int32 RecordCount, FRecordAction RecordRun)
	{
		AddExpectedErrorPlain(RecordMessage, EAutomationExpectedErrorFlags::Contains, RecordCount);
		FSKKBRecordLogCapture RecordCapture;
		RecordRun();
		for (auto RecordSeverity : {ELogVerbosity::Error, ELogVerbosity::Warning})
		{
			TestEqual(RecordMessage, RecordCapture.Count(RecordSeverity, RecordMessage),
				RecordSeverity == RecordLevel ? RecordCount : 0);
		}
	}

	void CheckLoad(int32 RecordScore)
	{
		auto RecordLoaded = FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending();
		if (TestEqual(TEXT("one play"), RecordLoaded.Num(), 1))
		{
			TestEqual(TEXT("score"), RecordLoaded[0].Score, RecordScore);
		}
	}
END_DEFINE_SPEC(FSKKBRecordQueueSpec)

void FSKKBRecordQueueSpec::Define()
{
	BeforeEach([this]()
	{
		RecordRoot = FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString();
		RecordTrace.Reset();
		RecordWritten.Reset();
		RecordUnreadable.Reset();
		RecordAppendedLine.Reset();
		RecordListFailure.Reset();
		RecordDeletes = RecordStop = 0;
		bRecordLie = bRecordOmit = bRecordFailWrite = bRecordPartial = bRecordFailHistoryList = false;
		RecordPlay = {};
		RecordPlay.RequestId = TEXT("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
		RecordPlay.Score = 50;
		RecordPlay.CreatedUtc = RecordPlay.PlayedAtUtc = FDateTime(2026, 7, 2);
		RecordOps.List = [this](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			const FString RecordFolder = FPaths::GetCleanFilename(RecordDir);
			RecordTrace += RecordFolder.Left(1);
			if (RecordFolder == RecordListFailure) return false;
			IFileManager::Get().FindFiles(RecordNames, *(RecordDir / TEXT("*")), true, false);
			if (bRecordOmit && RecordFolder == TEXT("pending"))
			{
				RecordNames.Remove(RecordPlay.RequestId + TEXT(".1.json"));
				bRecordOmit = false;
			}
			return true;
		};
		RecordOps.ReadText = [this](const FString& RecordPath, FString& RecordText)
		{
			return RecordPath != RecordUnreadable && FFileHelper::LoadFileToString(RecordText, *RecordPath);
		};
		RecordOps.WriteText = [this](const FString& RecordPath, const FString& RecordText)
		{
			RecordTrace += TEXT("W") + FPaths::GetExtension(FPaths::GetBaseFilename(RecordPath));
			RecordWritten = RecordText;
			const bool bRecordSaved = Write(RecordPath, bRecordPartial ? RecordText.Left(RecordText.Len()/2) : RecordText);
			RecordTrace += TEXT("!");
			return bRecordSaved && !bRecordFailWrite && !bRecordPartial;
		};
		RecordOps.Delete = [this](const FString& RecordPath)
		{
			RecordTrace += TEXT("D") + FPaths::GetExtension(FPaths::GetBaseFilename(RecordPath));
			return (!RecordStop || ++RecordDeletes < RecordStop)
				&& (bRecordLie || IFileManager::Get().Delete(*RecordPath));
		};
	});

	AfterEach([this]()
	{
		IFileManager::Get().DeleteDirectory(*RecordRoot, false, true);
	});

	It("creates both directories and round trips UTF8 without BOM", [this]()
	{
		FRecordStore RecordStore(RecordRoot, RecordEnv);
		TestTrue(TEXT("first"), RecordStore.SavePending(RecordPlay));
		RecordPlay.LastError = TEXT("\u98db\u884c");
		TestTrue(TEXT("second"), RecordStore.SavePending(RecordPlay));
		TestFalse(TEXT("old gone"), Exists(TEXT(".1.json")));
		TArray<uint8> RecordBytes;
		TestTrue(TEXT("raw"), FFileHelper::LoadFileToArray(RecordBytes, *Path(TEXT(".2.json")))
			&& !RecordBytes.IsEmpty() && RecordBytes[0] == '{' && RecordBytes.Last() == '}');
		auto RecordLoaded = RecordStore.LoadPending();
		if (TestEqual(TEXT("one"), RecordLoaded.Num(), 1))
			TestEqualSensitive(TEXT("unicode"), RecordLoaded[0].LastError, RecordPlay.LastError);
		RecordPlay.RequestId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
		TestTrue(TEXT("fresh drop"), RecordStore.MoveToDropped(RecordPlay, TEXT("")));
		TestTrue(TEXT("archive"), Exists(TEXT(".1.json"), true));
	});

	for (bool bRecordTorn : {true, false})
	{
		It(bRecordTorn ? "recovers before a torn write" : "uses complete bytes after flush failure", [this, bRecordTorn]()
		{
			FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
			TestTrue(TEXT("initial"), RecordStore.SavePending(RecordPlay));
			RecordPlay.Score++;
			bRecordPartial = bRecordTorn;
			bRecordFailWrite = true;
			TestFalse(TEXT("failed"), RecordStore.SavePending(RecordPlay));
			TestEqualSensitive(TEXT("no deletes"), RecordTrace, TEXT("pdW1!pdW2!"));
			TestTrue(TEXT("first intact"), Exists(TEXT(".1.json")));
			if (bRecordTorn)
				Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 1, [this]() { CheckLoad(50); });
			else CheckLoad(51);
		});
	}

	It("lists two versions and skips directories through the default operations", [this]()
	{
		const FString RecordOtherId = FGuid(0, 0, 0, 7).ToString(EGuidFormats::DigitsWithHyphensLower);
		const FString RecordPendingDir = RecordRoot / TEXT("dev/pending");
		TestTrue(TEXT("pending dir"), IFileManager::Get().MakeDirectory(*RecordPendingDir, true));
		TestTrue(TEXT("nested dir"), IFileManager::Get().MakeDirectory(*(RecordPendingDir / TEXT("nested")), true));
		TestTrue(TEXT("version-named dir"), IFileManager::Get().MakeDirectory(
			*(RecordPendingDir / (RecordPlay.RequestId + TEXT(".3.json"))), true));
		TestTrue(TEXT("first"), Write(Path(TEXT(".1.json")), Json(TEXT("queued"), TEXT("Y2A3B4"))));
		TestTrue(TEXT("second"), Write(RecordPendingDir / (RecordOtherId + TEXT(".1.json")),
			Json(TEXT("queued"), TEXT("Y2A3B5")).Replace(*RecordPlay.RequestId, *RecordOtherId)));
		FSKKBRecordLogCapture RecordCapture;
		auto RecordLoaded = FRecordStore(RecordRoot, RecordEnv).LoadPending();
		TestEqual(TEXT("two plays"), RecordLoaded.Num(), 2);
		TestEqual(TEXT("no unreadable warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Cannot read version")), 0);
		TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Cannot")), 0);
	});

	It("treats a missing directory as empty through the default operations", [this]()
	{
		FSKKBRecordLogCapture RecordCapture;
		TestTrue(TEXT("empty pending"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		TSet<FString> RecordCodes;
		TestTrue(TEXT("empty history"), FRecordStore(RecordRoot, RecordEnv).LoadIssuedCodes(RecordCodes)
			&& RecordCodes.IsEmpty());
		TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Cannot")), 0);
	});

	It("retries cleanup after a successful save", [this]()
	{
		Seed(1, Json());
		RecordStop = 1;
		RecordPlay.Score++;
		Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("saved"), FRecordStore(RecordRoot, RecordEnv, RecordOps).SavePending(RecordPlay));
		});
		RecordStop = 0;
		CheckLoad(51);
		TestEqualSensitive(TEXT("order"), RecordTrace, TEXT("pdW2!D1pdD1"));
	});

	It("verifies siblings before removing acknowledged code", [this]()
	{
		Seed(1, Json());
		Seed(2, Json());
		TestTrue(TEXT("retired"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::Retired);
		TestTrue(TEXT("confirmed"), RecordWritten.Contains(TEXT("\"player_id\":\"4K7M2P\"")));
		TestEqualSensitive(TEXT("order"), RecordTrace, TEXT("pdW3!pdD1D2pD3"));
		TestFalse(TEXT("empty"), Exists(TEXT(".1.json")) || Exists(TEXT(".2.json")) || Exists(TEXT(".3.json")));
	});

	for (int32 RecordAt = 1; RecordAt <= 4; ++RecordAt)
	{
		It(FString::Printf(TEXT("restarts after delete failure %d"), RecordAt), [this, RecordAt]()
		{
			for (int32 RecordI = 1; RecordI <= 3; ++RecordI) Seed(RecordI, Json());
			RecordStop = RecordAt;
			Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [this]()
			{
				TestTrue(TEXT("marker"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::MarkerKept);
			});
			TestEqualSensitive(TEXT("stops"), RecordTrace, FString(TEXT("pdW4!pdD1D2D3pD4")).Left(7 + 2*RecordAt + (RecordAt == 4)));
			RecordStop = 0;
			FRecordStore RecordRestart(RecordRoot, RecordEnv, RecordOps);
			TSet<FString> RecordCodes;
			TestTrue(TEXT("protected"), RecordRestart.LoadIssuedCodes(RecordCodes) && RecordCodes.Contains(TEXT("4K7M2P")));
			TestTrue(TEXT("retired"), RecordRestart.LoadPending().IsEmpty() && !Exists(TEXT(".4.json")));
		});
	}

	It("cleans even without a marker and protects the newest code on failure", [this]()
	{
		Seed(1, Json());
		bRecordPartial = true;
		TestTrue(TEXT("retired"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::Retired);
		TestFalse(TEXT("empty"), Exists(TEXT(".1.json")) || Exists(TEXT(".2.json")));
		RecordTrace.Reset();
		Seed(1, Json());
		Seed(2, Json(TEXT("queued"), TEXT("Y2A3B4")));
		RecordStop = 1;
		Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("risk"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::AtRisk);
		});
		TestEqualSensitive(TEXT("stop"), RecordTrace, TEXT("pdW3!pdD1"));
		RecordStop = 0;
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 1, [this]()
		{
			auto RecordLoaded = FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending();
			if (TestEqual(TEXT("one"), RecordLoaded.Num(), 1))
				TestEqualSensitive(TEXT("same code"), RecordLoaded[0].PlayerId, TEXT("Y2A3B4"));
		});
	});

	It("accepts a complete marker despite write failure", [this]()
	{
		Seed(1, Json());
		bRecordFailWrite = true;
		RecordStop = 1;
		Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("kept"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::MarkerKept);
		});
		RecordStop = 0;
		TestTrue(TEXT("terminal"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
		TestEqualSensitive(TEXT("order"), RecordTrace, TEXT("pdW2!pdD1pdD1pD2"));
	});

	It("done beats higher queued and blocks saving", [this]()
	{
		Seed(2, Json(TEXT("done"), TEXT("Y2A3B4")));
		Seed(5, Json(TEXT("queued"), TEXT("Y2A3B5")));
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		Logs(TEXT("terminal"), ELogVerbosity::Warning, 1, [&]()
		{
			TestFalse(TEXT("refused"), RecordStore.SavePending(RecordPlay));
		});
		TestTrue(TEXT("terminal"), RecordStore.LoadPending().IsEmpty());
		TestEqualSensitive(TEXT("order"), RecordTrace, TEXT("pdpdD5pD2"));
	});

	It("refuses saving beside a valid archive", [this]()
	{
		TestTrue(TEXT("archive"), FRecordStore(RecordRoot, RecordEnv).MoveToDropped(RecordPlay, TEXT("bad")));
		Seed(2, Json());
		Logs(TEXT("terminal"), ELogVerbosity::Warning, 1, [this]()
		{
			TestFalse(TEXT("refused"), FRecordStore(RecordRoot, RecordEnv, RecordOps).SavePending(RecordPlay));
		});
		TestEqualSensitive(TEXT("scan only"), RecordTrace, TEXT("pd"));
		TestTrue(TEXT("archive kept"), Exists(TEXT(".1.json"), true));
		TestTrue(TEXT("pending kept"), Exists(TEXT(".2.json")));
	});

	It("archives rejection before cleaning pending and retries after restart", [this]()
	{
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		Seed(1, Json());
		bRecordPartial = true;
		TestFalse(TEXT("failed"), RecordStore.MoveToDropped(RecordPlay, TEXT("bad")));
		TestTrue(TEXT("intact"), Exists(TEXT(".1.json")));
		bRecordPartial = false;
		RecordStop = 1;
		Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [&]()
		{
			TestTrue(TEXT("saved"), RecordStore.MoveToDropped(RecordPlay, TEXT("")));
		});
		TestTrue(TEXT("fields"), RecordWritten.Contains(TEXT("\"server_error\":\"\"")) && RecordWritten.Contains(TEXT("dropped_utc")));
		TestEqualSensitive(TEXT("order"), RecordTrace, TEXT("pdW2!pdW3!D1"));
		RecordStop = 0;
		TestTrue(TEXT("terminal"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
		TestTrue(TEXT("archive kept"), Exists(TEXT(".3.json"), true) && !Exists(TEXT(".1.json")));
	});

	It("requires archive fields and shares numbering", [this]()
	{
		Seed(1, Json());
		FRecordStore RecordStore(RecordRoot, RecordEnv);
		TestTrue(TEXT("drop"), RecordStore.MoveToDropped(RecordPlay, TEXT("bad")));
		TestTrue(TEXT("second"), Exists(TEXT(".2.json"), true) && !Exists(TEXT(".1.json")));
		TestTrue(TEXT("ordinary"), Write(Path(TEXT(".2.json"), true), Json()));
		Seed(1, Json());
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 1, [this]() { CheckLoad(50); });
	});

	It("counts torn unknown failed and preexisting numeric versions", [this]()
	{
		Seed(1, Json());
		Seed(2, TEXT("{"));
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		TestTrue(TEXT("third"), RecordStore.SavePending(RecordPlay) && Exists(TEXT(".3.json")));
		RecordUnreadable = Path(TEXT(".3.json"));
		TestTrue(TEXT("fourth"), FRecordStore(RecordRoot, RecordEnv, RecordOps).SavePending(RecordPlay) && Exists(TEXT(".4.json")));
		TestTrue(TEXT("unknown kept"), Exists(TEXT(".3.json")));
		Seed(9, Json());
		Seed(10, Json());
		TestTrue(TEXT("eleven"), FRecordStore(RecordRoot, RecordEnv).SavePending(RecordPlay) && Exists(TEXT(".11.json")));
		RecordTrace.Reset();
		TestTrue(TEXT("limit"), Write(Path(TEXT(".999999999999999999.json")), Json()));
		Logs(TEXT("sequence exhausted"), ELogVerbosity::Error, 1, [&]()
		{
			TestFalse(TEXT("overflow"), RecordStore.SavePending(RecordPlay));
		});
		TestEqualSensitive(TEXT("scan only"), RecordTrace, TEXT("pd"));
	});

	It("ignores nonversions and reports legacy names together", [this]()
	{
		for (const TCHAR* RecordSuffix : {TEXT(".01.json"), TEXT(".0.json"), TEXT(".-1.json"), TEXT(".+1.json"),
			TEXT(".x.json"), TEXT(".1000000000000000000.json"), TEXT(".1.json.bak"), TEXT(".json"),
			TEXT(".json.tmp"), TEXT(".json.new")})
			TestTrue(TEXT("fixture"), Write(Path(RecordSuffix), Json()));
		TestTrue(TEXT("uppercase"), Write(Path(TEXT(".8.json")).Replace(*RecordPlay.RequestId, *RecordPlay.RequestId.ToUpper()), Json()));
		TestTrue(TEXT("dots"), Write(Path(TEXT(".1.json")).Replace(*RecordPlay.RequestId, TEXT("a.b")),
			Json().Replace(*RecordPlay.RequestId, TEXT("a.b"))));
		// Fix the listing order so the bare .json cannot match a longer name by prefix.
		auto RecordList = RecordOps.List;
		RecordOps.List = [RecordList](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			if (!RecordList(RecordDir, RecordNames)) return false;
			RecordNames.Sort();
			return true;
		};
		{
			AddExpectedErrorPlain(TEXT("legacy"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			TestTrue(TEXT("ignored"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
			const FString RecordMessage = TEXT("Ignoring legacy queue files ") + Path(TEXT(".json"))
				+ TEXT(", ") + Path(TEXT(".json.new")) + TEXT(", ") + Path(TEXT(".json.tmp"));
			TestEqual(TEXT("all legacy names"), RecordCapture.Count(ELogVerbosity::Warning, *RecordMessage), 1);
			TestEqual(TEXT("no legacy error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("legacy")), 0);
		}
		TestTrue(TEXT("untouched"), Exists(TEXT(".json")) && Exists(TEXT(".json.tmp")) && Exists(TEXT(".json.new")));
		Seed(3, Json().Replace(*RecordPlay.RequestId, TEXT("different")));
		IFileManager::Get().Delete(*Path(TEXT(".json")));
		IFileManager::Get().Delete(*Path(TEXT(".json.tmp")));
		IFileManager::Get().Delete(*Path(TEXT(".json.new")));
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 1, [this]()
		{
			TestTrue(TEXT("mismatch"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		});
	});

	It("defaults absent and null durations to the server's legacy value", [this]()
	{
		for (const FString& Payload : {Json(), Json().Replace(TEXT("\"score\":"), TEXT("\"duration_s\":null,\"score\":"))})
		{
			Seed(1, Payload);
			const auto Plays = FRecordStore(RecordRoot, RecordEnv).LoadPending();
			if (!TestEqual(TEXT("loaded"), Plays.Num(), 1)) return;
			TestEqual(TEXT("default seconds"), Plays[0].DurationS, 180);
		}
	});

	It("rejects corrupt durations instead of changing a replay to 180", [this]()
	{
		int32 Sequence = 0;
		for (const TCHAR* Token : {TEXT("0"), TEXT("3601"), TEXT("\"60\""), TEXT("60.5")})
		{
			Seed(++Sequence, Json().Replace(TEXT("\"score\":"), *FString::Printf(TEXT("\"duration_s\":%s,\"score\":"), Token)));
		}
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 4, [this]()
		{
			TestTrue(TEXT("none"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		});
	});

	It("keeps malformed numbers and missing codes beside a valid version", [this]()
	{
		Seed(1, Json(TEXT("done")));
		Seed(2, Json(TEXT("queued")));
		int32 RecordSeq = 2;
		for (const TCHAR* RecordToken : {TEXT("\"50\""), TEXT("true"), TEXT("50.5"), TEXT("5e1")})
			Seed(++RecordSeq, Json().Replace(TEXT(":50,"), *(FString(TEXT(":")) + RecordToken + TEXT(","))));
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 6, [this]()
		{
			TestTrue(TEXT("none"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		});
		Seed(7, Json());
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 6, [this]() { CheckLoad(50); });
		for (int32 RecordI = 1; RecordI <= 6; ++RecordI)
			TestTrue(TEXT("kept"), Exists(FString::Printf(TEXT(".%d.json"), RecordI)));
	});

	for (bool bRecordLower : {true, false})
	{
		It(bRecordLower ? "defers unknown lower version" : "defers unknown marker", [this, bRecordLower]()
		{
			Seed(1, Json());
			Seed(2, Json(TEXT("done"), TEXT("4K7M2P")));
			auto RecordOther = RecordPlay;
			RecordOther.RequestId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
			RecordOther.Score++;
			TestTrue(TEXT("other"), FRecordStore(RecordRoot, RecordEnv).SavePending(RecordOther));
			RecordUnreadable = Path(bRecordLower ? TEXT(".1.json") : TEXT(".2.json"));
			Logs(TEXT("Cannot read version"), ELogVerbosity::Warning, 1, [this]() { CheckLoad(51); });
			TestEqualSensitive(TEXT("untouched"), RecordTrace, TEXT("pd"));
			RecordUnreadable.Reset();
			CheckLoad(51);
			TestEqualSensitive(TEXT("clean"), RecordTrace, TEXT("pdpdD1pD2"));
		});
	}

	It("defers an ID whose archive cannot be read", [this]()
	{
		TestTrue(TEXT("archive"), FRecordStore(RecordRoot, RecordEnv).MoveToDropped(RecordPlay, TEXT("bad")));
		Seed(2, Json());
		RecordUnreadable = Path(TEXT(".1.json"), true);
		Logs(TEXT("Cannot read version"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("deferred"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
		});
		TestEqualSensitive(TEXT("untouched"), RecordTrace, TEXT("pd"));
		RecordUnreadable.Reset();
		TestTrue(TEXT("terminal"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
		TestEqualSensitive(TEXT("cleaned"), RecordTrace, TEXT("pdpdD2"));
		TestTrue(TEXT("archive remains"), Exists(TEXT(".1.json"), true));
		TestFalse(TEXT("pending gone"), Exists(TEXT(".2.json")));
	});

	It("keeps the archive bytes from a failed write", [this]()
	{
		Seed(1, Json());
		bRecordFailWrite = true;
		TestFalse(TEXT("failed"), FRecordStore(RecordRoot, RecordEnv, RecordOps).MoveToDropped(RecordPlay, TEXT("bad")));
		TestEqualSensitive(TEXT("no cleanup"), RecordTrace, TEXT("pdW2!"));
		TestTrue(TEXT("pending kept"), Exists(TEXT(".1.json")));
		TestTrue(TEXT("archive bytes"), Exists(TEXT(".2.json"), true));
		bRecordFailWrite = false;
		TestTrue(TEXT("terminal"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		TestTrue(TEXT("archive kept"), Exists(TEXT(".2.json"), true));
		TestFalse(TEXT("pending cleaned"), Exists(TEXT(".1.json")));
	});

	It("aborts incomplete scans", [this]()
	{
		Seed(1, Json(TEXT("done"), TEXT("4K7M2P")));
		for (const TCHAR* RecordFolder : {TEXT("pending"), TEXT("dropped")})
		{
			RecordListFailure = RecordFolder;
			Logs(TEXT("Cannot list"), ELogVerbosity::Error, 2, [this]()
			{
				FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
				TSet<FString> RecordCodes;
				TestFalse(TEXT("history"), RecordStore.LoadIssuedCodes(RecordCodes));
				TestTrue(TEXT("empty"), RecordStore.LoadPending().IsEmpty());
			});
		}
		TestTrue(TEXT("untouched"), Exists(TEXT(".1.json")) && !RecordTrace.Contains(TEXT("D"), ESearchCase::CaseSensitive));
	});

	for (bool bRecordFalseDelete : {true, false})
	{
		It(bRecordFalseDelete ? "detects false delete" : "detects omitted sibling", [this, bRecordFalseDelete]()
		{
			Seed(1, Json());
			Seed(2, Json());
			bRecordLie = bRecordFalseDelete;
			// Omit on the post-write scan, then report all siblings on verification.
			auto RecordList = RecordOps.List;
			RecordOps.List = [this, RecordList, bRecordFalseDelete](const FString& RecordDir, TArray<FString>& RecordNames)
			{
				bRecordOmit = !bRecordFalseDelete && RecordTrace == TEXT("pdW3!");
				return RecordList(RecordDir, RecordNames);
			};
			Logs(TEXT("Cannot verify"), ELogVerbosity::Warning, 1, [this]()
			{
				TestTrue(TEXT("kept"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::MarkerKept);
			});
			TestEqualSensitive(TEXT("no marker delete"), RecordTrace,
				bRecordFalseDelete ? TEXT("pdW3!pdD1D2p") : TEXT("pdW3!pdD2p"));
			TestTrue(TEXT("protected"), Exists(TEXT(".1.json")) && Exists(TEXT(".3.json")));
		});
	}

	It("keeps the confirmed marker and unreadable sibling untouched", [this]()
	{
		Seed(1, Json());
		RecordUnreadable = Path(TEXT(".1.json"));
		Logs(TEXT("Cannot read version"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("marker kept"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done())
				== FRecordResult::MarkerKept);
		});
		TestEqualSensitive(TEXT("no deletes"), RecordTrace, TEXT("pdW2!pd"));
		TestTrue(TEXT("both retained"), Exists(TEXT(".1.json")) && Exists(TEXT(".2.json")));
	});

	for (bool bRecordAfterWrite : {false, true})
	{
		It(bRecordAfterWrite ? "stops retirement on failed rescan" : "stops retirement on failed initial scan",
			[this, bRecordAfterWrite]()
		{
			Seed(1, Json());
			auto RecordList = RecordOps.List;
			RecordOps.List = [this, RecordList, bRecordAfterWrite](const FString& RecordDir, TArray<FString>& RecordNames)
			{
				if (!bRecordAfterWrite || RecordTrace.Contains(TEXT("!"))) RecordListFailure = TEXT("pending");
				return RecordList(RecordDir, RecordNames);
			};
			Logs(TEXT("Cannot list"), ELogVerbosity::Error, 1, [this]()
			{
				TestTrue(TEXT("unverified"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done())
					== FRecordResult::AtRisk);
			});
			TestEqualSensitive(TEXT("no deletes"), RecordTrace, bRecordAfterWrite ? TEXT("pdW2!p") : TEXT("p"));
			TestTrue(TEXT("original intact"), Exists(TEXT(".1.json")));
			TestEqual(TEXT("write attempted"), Exists(TEXT(".2.json")), bRecordAfterWrite);
		});
	}

	It("retains an existing rejection archive and clears all pending versions", [this]()
	{
		TestTrue(TEXT("archive"), FRecordStore(RecordRoot, RecordEnv).MoveToDropped(RecordPlay, TEXT("bad")));
		Seed(2, Json());
		TestTrue(TEXT("archive kept"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done())
			== FRecordResult::MarkerKept);
		TestEqualSensitive(TEXT("archive wins"), RecordTrace, TEXT("pdW3!pdD2D3"));
		TestTrue(TEXT("archive remains"), Exists(TEXT(".1.json"), true));
		TestFalse(TEXT("no pending"), Exists(TEXT(".2.json")) || Exists(TEXT(".3.json")));
	});

	It("reports risk when a successful write leaves no valid marker and cleanup fails", [this]()
	{
		Seed(1, Json());
		bRecordPartial = true;
		RecordStop = 1;
		auto RecordWrite = RecordOps.WriteText;
		RecordOps.WriteText = [RecordWrite](const FString& RecordPath, const FString& RecordText)
		{
			RecordWrite(RecordPath, RecordText);
			return true;
		};
		Logs(TEXT("Cannot delete"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("unprotected"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done())
				== FRecordResult::AtRisk);
		});
		TestEqualSensitive(TEXT("live copy protected"), RecordTrace, TEXT("pdW2!pdD2"));
		TestTrue(TEXT("both retained"), Exists(TEXT(".1.json")) && Exists(TEXT(".2.json")));
	});

	It("unions history with every valid pending and dropped code", [this]()
	{
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		TSet<FString> RecordCodes;
		TestTrue(TEXT("missing"), RecordStore.LoadIssuedCodes(RecordCodes));
		RecordPlay.State = ESKKBPlayState::Queued;
		RecordPlay.PlayerId = TEXT("Y2A3B4");
		TestTrue(TEXT("archive"), RecordStore.MoveToDropped(RecordPlay, TEXT("bad")));
		Seed(2, Json(TEXT("queued"), TEXT("Y2A3B5")));
		Seed(3, Json(TEXT("done"), TEXT("4K7M2P")));
		const FString RecordHistory = RecordRoot / TEXT("dev/issued-codes.txt");
		TestTrue(TEXT("tail"), Write(RecordHistory, TEXT("Y2A3B6")));
		TestTrue(TEXT("append"), RecordStore.AppendIssuedCode(TEXT("Y2A3B7")));
		TestTrue(TEXT("read"), RecordStore.LoadIssuedCodes(RecordCodes));
		for (const TCHAR* RecordCode : {TEXT("Y2A3B4"), TEXT("Y2A3B5"), TEXT("4K7M2P"), TEXT("Y2A3B6"), TEXT("Y2A3B7")})
			TestTrue(RecordCode, RecordCodes.Contains(RecordCode));
		RecordUnreadable = RecordHistory;
		Logs(TEXT("Cannot read issued"), ELogVerbosity::Error, 1, [&]()
		{
			TestFalse(TEXT("unreadable"), RecordStore.LoadIssuedCodes(RecordCodes));
		});
		TestTrue(TEXT("safe append"), RecordStore.AppendIssuedCode(TEXT("Y2A3B8")));
	});

	It("fails history when the environment listing is incomplete", [this]()
	{
		TestTrue(TEXT("history"), FRecordStore(RecordRoot, RecordEnv).AppendIssuedCode(TEXT("Y2A3B4")));
		auto RecordList = RecordOps.List;
		RecordOps.List = [RecordList](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			if (FPaths::GetCleanFilename(RecordDir) == TEXT("dev")) return false;
			return RecordList(RecordDir, RecordNames);
		};
		Logs(TEXT("Cannot list"), ELogVerbosity::Error, 1, [this]()
		{
			TSet<FString> RecordCodes;
			TestFalse(TEXT("history"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadIssuedCodes(RecordCodes));
		});
	});

	It("separates an append when the history listing is incomplete", [this]()
	{
		TestTrue(TEXT("first"), FRecordStore(RecordRoot, RecordEnv).AppendIssuedCode(TEXT("Y2A3B4")));
		RecordOps.AppendLine = [this](const FString& RecordPath, const FString& RecordText)
		{
			RecordAppendedLine = RecordText;
			return FFileHelper::SaveStringToFile(RecordText + TEXT("\n"), *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		};
		auto RecordList = RecordOps.List;
		bRecordFailHistoryList = true;
		RecordOps.List = [this, RecordList](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			if (bRecordFailHistoryList && FPaths::GetCleanFilename(RecordDir) == TEXT("dev")) return false;
			return RecordList(RecordDir, RecordNames);
		};
		TestTrue(TEXT("second"), FRecordStore(RecordRoot, RecordEnv, RecordOps).AppendIssuedCode(TEXT("Y2A3B5")));
		TestTrue(TEXT("new line"), RecordAppendedLine.StartsWith(TEXT("\n")));
		bRecordFailHistoryList = false;
		TSet<FString> RecordCodes;
		TestTrue(TEXT("reload"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadIssuedCodes(RecordCodes));
		TestTrue(TEXT("first code"), RecordCodes.Contains(TEXT("Y2A3B4")));
		TestTrue(TEXT("second code"), RecordCodes.Contains(TEXT("Y2A3B5")));
	});

	It("never truncates a version omitted from the initial listing", [this]()
	{
		Seed(1, Json());
		bRecordOmit = true;
		RecordOps.WriteText = nullptr;
		RecordPlay.Score++;
		TestFalse(TEXT("collision"), FRecordStore(RecordRoot, RecordEnv, RecordOps).SavePending(RecordPlay));
		CheckLoad(50);
	});

	It("retains the marker when the first scan missed a sibling", [this]()
	{
		Seed(1, Json());
		Seed(2, Json());
		bRecordOmit = true;
		Logs(TEXT("Cannot verify"), ELogVerbosity::Warning, 1, [this]()
		{
			TestTrue(TEXT("marker"), FRecordStore(RecordRoot, RecordEnv, RecordOps).RetireAcknowledged(Done()) == FRecordResult::MarkerKept);
		});
		TestEqualSensitive(TEXT("stops at rescan"), RecordTrace, TEXT("pdW3!pd"));
		TestTrue(TEXT("protected"), Exists(TEXT(".1.json")) && Exists(TEXT(".3.json")));
		TestTrue(TEXT("restart"), FRecordStore(RecordRoot, RecordEnv, RecordOps).LoadPending().IsEmpty());
	});

	It("reserves a failed sequence even when no bytes reached disk", [this]()
	{
		RecordOps.WriteText = [this](const FString& RecordPath, const FString& RecordText)
		{
			RecordTrace += TEXT("W") + FPaths::GetExtension(FPaths::GetBaseFilename(RecordPath));
			return false;
		};
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		TestFalse(TEXT("pending"), RecordStore.SavePending(RecordPlay));
		TestFalse(TEXT("archive"), RecordStore.MoveToDropped(RecordPlay, TEXT("bad")));
		TestEqualSensitive(TEXT("distinct"), RecordTrace, TEXT("pdW1pdW2"));
	});

	It("rejects malformed ids and state combinations before IO", [this]()
	{
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		Logs(TEXT("Refusing play"), ELogVerbosity::Error, 5, [&]()
		{
			TestFalse(TEXT("done"), RecordStore.SavePending(Done()));
			TestFalse(TEXT("done archive"), RecordStore.MoveToDropped(Done(), TEXT("")));
			RecordPlay.PlayerId = TEXT("4K7M2P");
			TestFalse(TEXT("coded submitting"), RecordStore.SavePending(RecordPlay));
			RecordPlay.State = ESKKBPlayState::Queued;
			TestFalse(TEXT("server code"), RecordStore.SavePending(RecordPlay));
			RecordPlay.PlayerId = TEXT("Y2A3B4");
			RecordPlay.RequestId = TEXT("../invalid");
			TestFalse(TEXT("path"), RecordStore.SavePending(RecordPlay));
		});
		TestTrue(TEXT("no IO"), RecordTrace.IsEmpty());
	});

	It("requires typed metadata and canonical UTC", [this]()
	{
		Seed(1, Json().Replace(TEXT("\"attempts\":0"), TEXT("\"attempts\":true")));
		Seed(2, Json().Replace(TEXT("\"last_error\":\"\""), TEXT("\"last_error\":0")));
		Seed(3, Json().Replace(TEXT(".000Z"), TEXT("+00:00")));
		Seed(4, Json().Replace(TEXT("\"dev\""), TEXT("\"prod\"")));
		Seed(5, Json().Replace(TEXT("\"player_id\":\"\""), TEXT("\"player_id\":false")));
		Logs(TEXT("invalid queue file"), ELogVerbosity::Error, 5, [this]()
		{
			TestTrue(TEXT("none"), FRecordStore(RecordRoot, RecordEnv).LoadPending().IsEmpty());
		});
	});

	It("rejects wrong environment before IO and sorts by time then id", [this]()
	{
		FRecordStore RecordStore(RecordRoot, RecordEnv, RecordOps);
		RecordPlay.Environment = ESKKBRecordEnvironment::Prod;
		Logs(TEXT("Refusing play"), ELogVerbosity::Error, 3, [&]()
		{
			TestFalse(TEXT("pending"), RecordStore.SavePending(RecordPlay));
			TestFalse(TEXT("archive"), RecordStore.MoveToDropped(RecordPlay, TEXT("")));
			TestTrue(TEXT("retire"), RecordStore.RetireAcknowledged(Done()) == FRecordResult::AtRisk);
		});
		TestTrue(TEXT("no calls"), RecordTrace.IsEmpty());
		RecordPlay.Environment = RecordEnv;
		for (int32 RecordI : {1, 3, 2})
		{
			RecordPlay.RequestId = FGuid(0,0,0,RecordI).ToString(EGuidFormats::DigitsWithHyphensLower);
			RecordPlay.Score = RecordI;
			RecordPlay.CreatedUtc = FDateTime(2026, 7, RecordI == 1 ? 3 : 2);
			TestTrue(TEXT("save"), RecordStore.SavePending(RecordPlay));
		}
		auto RecordLoaded = RecordStore.LoadPending();
		if (!TestEqual(TEXT("three"), RecordLoaded.Num(), 3)) return;
		TestEqual(TEXT("first"), RecordLoaded[0].Score, 2);
		TestEqual(TEXT("tie"), RecordLoaded[1].Score, 3);
		TestEqual(TEXT("latest"), RecordLoaded[2].Score, 1);
	});
}

#endif
