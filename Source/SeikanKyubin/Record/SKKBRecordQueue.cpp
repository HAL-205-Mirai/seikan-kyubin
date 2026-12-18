#include "Record/SKKBRecordQueue.h"

#include "Dom/JsonObject.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Record/SKKBRecordCodes.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	/** The folders and file names below Root/<dev|prod>/. */
	const TCHAR* const RecordQueuePendingFolder = TEXT("pending");
	const TCHAR* const RecordQueueDroppedFolder = TEXT("dropped");
	const TCHAR* const RecordQueueCodesFileName = TEXT("issued-codes.txt");

	using FRecordQueueJsonWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	/** One queue file. ServerError != nullptr adds server_error and dropped_utc. */
	FString RecordSerializePlay(const FSKKBPlayData& Play, const FString* ServerError)
	{
		FString RecordJson;
		const TSharedRef<FRecordQueueJsonWriter> RecordWriter =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&RecordJson);
		RecordWriter->WriteObjectStart();
		RecordWriter->WriteValue(TEXT("request_id"), Play.RequestId);
		RecordWriter->WriteValue(TEXT("env"), FString(LexToString(Play.Environment)));
		RecordWriter->WriteValue(TEXT("state"), FString(LexToString(Play.State)));
		if (Play.State != ESKKBPlayState::Submitting)
		{
			RecordWriter->WriteValue(TEXT("player_id"), Play.PlayerId);
		}
		RecordWriter->WriteValue(TEXT("score"), Play.Score);
		RecordWriter->WriteValue(TEXT("max_combo"), Play.MaxCombo);
		RecordWriter->WriteValue(TEXT("duration_s"), Play.DurationS);
		RecordWriter->WriteValue(TEXT("datetime"), Play.PlayedAtUtc.ToIso8601());
		RecordWriter->WriteValue(TEXT("created_utc"), Play.CreatedUtc.ToIso8601());
		RecordWriter->WriteValue(TEXT("attempts"), Play.Attempts);
		RecordWriter->WriteValue(TEXT("last_error"), Play.LastError);
		if (ServerError != nullptr)
		{
			RecordWriter->WriteValue(TEXT("server_error"), *ServerError);
			RecordWriter->WriteValue(TEXT("dropped_utc"), FDateTime::UtcNow().ToIso8601());
		}
		RecordWriter->WriteObjectEnd();
		RecordWriter->Close();
		return RecordJson;
	}

	/** True for a JSON number token made of digits only: no sign, decimal point or exponent. */
	bool RecordTryGetNonNegativeInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, int32& OutValue)
	{
		const TSharedPtr<FJsonValue> RecordField = Object->TryGetField(Field);
		if (!RecordField.IsValid() || RecordField->Type != EJson::Number)
		{
			return false;
		}
		// The reader is asked to keep the number token, so 5e1 and 50.5 can be told apart from 50.
		FString RecordToken;
		if (!RecordField->TryGetString(RecordToken) || RecordToken.IsEmpty())
		{
			return false;
		}
		for (const TCHAR RecordChar : RecordToken)
		{
			if (RecordChar < TEXT('0') || RecordChar > TEXT('9'))
			{
				return false;
			}
		}
		if (RecordToken.Len() > 10)
		{
			return false;
		}
		const int64 RecordParsed = FCString::Atoi64(*RecordToken);
		if (RecordParsed > MAX_int32)
		{
			return false;
		}
		OutValue = static_cast<int32>(RecordParsed);
		return true;
	}

	bool RecordTryParseState(const FString& Text, ESKKBPlayState& OutState)
	{
		if (Text.Equals(LexToString(ESKKBPlayState::Submitting), ESearchCase::CaseSensitive))
		{
			OutState = ESKKBPlayState::Submitting;
			return true;
		}
		if (Text.Equals(LexToString(ESKKBPlayState::Queued), ESearchCase::CaseSensitive))
		{
			OutState = ESKKBPlayState::Queued;
			return true;
		}
		if (Text.Equals(LexToString(ESKKBPlayState::Done), ESearchCase::CaseSensitive))
		{
			OutState = ESKKBPlayState::Done;
			return true;
		}
		return false;
	}

	bool RecordValidId(const FString& RecordId)
	{
		FGuid RecordGuid;
		return RecordId.Len() == 36 && FGuid::ParseExact(RecordId, EGuidFormats::DigitsWithHyphensLower, RecordGuid)
			&& RecordGuid.ToString(EGuidFormats::DigitsWithHyphensLower).Equals(RecordId, ESearchCase::CaseSensitive);
	}

	bool RecordVersionName(const FString& RecordName, FString& RecordId, int64& RecordSeq)
	{
		if (RecordName.Len() < 43 || RecordName.Len() > 60 || RecordName[36] != '.'
			|| !RecordName.EndsWith(TEXT(".json"), ESearchCase::CaseSensitive) || RecordName[37] == '0')
		{
			return false;
		}
		RecordId = RecordName.Left(36);
		if (!RecordValidId(RecordId))
		{
			return false;
		}
		RecordSeq = 0;
		for (int32 RecordI = 37; RecordI < RecordName.Len() - 5; ++RecordI)
		{
			const TCHAR RecordDigit = RecordName[RecordI];
			if (RecordDigit < '0' || RecordDigit > '9')
			{
				return false;
			}
			RecordSeq = RecordSeq * 10 + RecordDigit - '0';
		}
		return true;
	}

	bool RecordValidPlay(const FSKKBPlayData& RecordPlay)
	{
		if (!RecordValidId(RecordPlay.RequestId) || RecordPlay.Score < 0 || RecordPlay.MaxCombo < 0
			|| !FSKKBPlayData::IsValidDuration(RecordPlay.DurationS) || RecordPlay.Attempts < 0) return false;
		switch (RecordPlay.State)
		{
		case ESKKBPlayState::Submitting: return RecordPlay.PlayerId.IsEmpty();
		case ESKKBPlayState::Queued: return SKKBRecordCodes::IsValidVenueCode(RecordPlay.PlayerId);
		case ESKKBPlayState::Done: return SKKBRecordCodes::IsValidPlayerCode(RecordPlay.PlayerId);
		default: return false;
		}
	}

	bool RecordTryReadPlay(const FString& RecordText, const FString& RecordId, ESKKBRecordEnvironment RecordEnv,
		bool bRecordArchive, FSKKBPlayData& RecordPlay)
	{
		TSharedPtr<FJsonObject> RecordObject;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(RecordText), RecordObject,
			FJsonSerializer::EFlags::StoreNumbersAsStrings) || !RecordObject) return false;

		auto RecordStringField = [&](const TCHAR* RecordKey, FString& RecordValue)
		{
			return RecordObject->HasTypedField<EJson::String>(RecordKey)
				&& RecordObject->TryGetStringField(RecordKey, RecordValue);
		};
		auto RecordUtcField = [&](const TCHAR* RecordKey, FDateTime& RecordTime)
		{
			FString RecordIso;
			return RecordStringField(RecordKey, RecordIso) && FDateTime::ParseIso8601(*RecordIso, RecordTime)
				&& RecordIso.Equals(RecordTime.ToIso8601(), ESearchCase::CaseSensitive);
		};
		FString RecordEnvText, RecordStateText, RecordError;
		FDateTime RecordDropped;
		RecordPlay.Environment = RecordEnv;
		// Old queue files predate duration_s. Match the server's missing/null default on replay.
		RecordPlay.DurationS = FSKKBPlayData::DefaultDurationS;
		if (RecordObject->HasField(TEXT("duration_s")) && !RecordObject->HasTypedField<EJson::Null>(TEXT("duration_s"))
			&& !RecordTryGetNonNegativeInt(RecordObject, TEXT("duration_s"), RecordPlay.DurationS)) return false;
		return RecordStringField(TEXT("request_id"), RecordPlay.RequestId)
			&& RecordPlay.RequestId.Equals(RecordId, ESearchCase::CaseSensitive)
			&& RecordStringField(TEXT("env"), RecordEnvText)
			&& RecordEnvText.Equals(LexToString(RecordEnv), ESearchCase::CaseSensitive)
			&& RecordStringField(TEXT("state"), RecordStateText) && RecordTryParseState(RecordStateText, RecordPlay.State)
			&& (!RecordObject->HasField(TEXT("player_id")) || RecordStringField(TEXT("player_id"), RecordPlay.PlayerId))
			&& RecordTryGetNonNegativeInt(RecordObject, TEXT("score"), RecordPlay.Score)
			&& RecordTryGetNonNegativeInt(RecordObject, TEXT("max_combo"), RecordPlay.MaxCombo)
			&& RecordTryGetNonNegativeInt(RecordObject, TEXT("attempts"), RecordPlay.Attempts)
			&& RecordUtcField(TEXT("datetime"), RecordPlay.PlayedAtUtc)
			&& RecordUtcField(TEXT("created_utc"), RecordPlay.CreatedUtc)
			&& RecordStringField(TEXT("last_error"), RecordPlay.LastError)
			&& (!bRecordArchive || (RecordPlay.State != ESKKBPlayState::Done
				&& RecordStringField(TEXT("server_error"), RecordError) && RecordUtcField(TEXT("dropped_utc"), RecordDropped)))
			&& RecordValidPlay(RecordPlay);
	}

	struct FRecordVersion
	{
		FString Path;
		int64 Sequence = 0;
		FSKKBPlayData Play;
		bool bValid = false;
		bool IsDone() const { return bValid && Play.State == ESKKBPlayState::Done; }
	};
}

struct FSKKBRecordQueue::FRecordGroup
{
	TArray<FRecordVersion> Pending;
	TArray<FString> Unknown;
	TArray<FString> Invalid;
	TArray<FString> Codes;
	bool bDropped = false;

	// Pending is sorted by sequence. A terminal marker always outranks a live play.
	const FRecordVersion* Authority() const
	{
		const FRecordVersion* RecordBest = nullptr;
		for (const auto& RecordFile : Pending)
		{
			if (RecordFile.IsDone() || (RecordFile.bValid && (!RecordBest || !RecordBest->IsDone())))
			{
				RecordBest = &RecordFile;
			}
		}
		return RecordBest;
	}
};

FSKKBRecordQueue::FSKKBRecordQueue(const FString& Root, ESKKBRecordEnvironment InEnvironment,
	FSKKBRecordFileOps InOps)
	: Environment(InEnvironment)
	, Ops(MoveTemp(InOps))
	, EnvironmentDir(FPaths::Combine(Root, LexToString(InEnvironment)))
{
	if (!Ops.WriteText)
	{
		Ops.WriteText = [](const FString& RecordPath, const FString& RecordText)
		{
			auto& RecordPlatform = FPlatformFileManager::Get().GetPlatformFile();
			if (!RecordPlatform.CreateDirectoryTree(*FPaths::GetPath(RecordPath))) return false;
			// A successful listing can still omit an entry. OpenWrite would truncate it.
			if (RecordPlatform.FileExists(*RecordPath)) return false;
			TUniquePtr<IFileHandle> RecordHandle(RecordPlatform.OpenWrite(*RecordPath));
			FTCHARToUTF8 RecordBytes(*RecordText);
			return RecordHandle && RecordHandle->Write(reinterpret_cast<const uint8*>(RecordBytes.Get()), RecordBytes.Length())
				&& RecordHandle->Flush(true);
		};
	}
	if (!Ops.Delete)
	{
		Ops.Delete = [](const FString& RecordPath)
		{
			return FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*RecordPath);
		};
	}
	if (!Ops.List)
	{
#if PLATFORM_WINDOWS
		Ops.List = [](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			RecordNames.Reset();
			// Win32 enumeration reports its own failures. IterateDirectory treats a failed FindFirstFileW or
			// FindNextFileW as the end of the directory, so a short listing would look complete.
			const FString RecordPattern = FPaths::Combine(RecordDir, TEXT("*"));
			WIN32_FIND_DATAW RecordFindData;
			const HANDLE RecordFind = ::FindFirstFileW(*RecordPattern, &RecordFindData);
			if (RecordFind == INVALID_HANDLE_VALUE)
			{
				const DWORD RecordError = ::GetLastError();
				return RecordError == ERROR_PATH_NOT_FOUND || RecordError == ERROR_FILE_NOT_FOUND;
			}
			bool bRecordComplete = true;
			for (;;)
			{
				const FString RecordName(RecordFindData.cFileName);
				if (RecordName != TEXT(".") && RecordName != TEXT("..")
					&& (RecordFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
				{
					RecordNames.Add(RecordName);
				}
				if (!::FindNextFileW(RecordFind, &RecordFindData))
				{
					bRecordComplete = ::GetLastError() == ERROR_NO_MORE_FILES;
					break;
				}
			}
			::FindClose(RecordFind);
			if (!bRecordComplete)
			{
				RecordNames.Reset();
			}
			return bRecordComplete;
		};
#else
		Ops.List = [](const FString& RecordDir, TArray<FString>& RecordNames)
		{
			// This platform's directory enumeration cannot report a failure or a short listing: a missing
			// directory, an unreadable one and an empty one all look the same.
			RecordNames.Reset();
			auto& RecordPlatform = FPlatformFileManager::Get().GetPlatformFile();
			return !RecordPlatform.DirectoryExists(*RecordDir) || RecordPlatform.IterateDirectory(*RecordDir,
				[&](const TCHAR* RecordPath, bool bRecordDirectory)
				{
					if (!bRecordDirectory)
					{
						RecordNames.Add(FPaths::GetCleanFilename(RecordPath));
					}
					return true;
				});
		};
#endif
	}
	if (!Ops.AppendLine)
	{
		Ops.AppendLine = [](const FString& RecordPath, const FString& RecordLine)
		{
			return FFileHelper::SaveStringToFile(RecordLine + TEXT("\n"), *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		};
	}
	if (!Ops.ReadText)
	{
		Ops.ReadText = [](const FString& RecordPath, FString& RecordText)
		{
			return FFileHelper::LoadFileToString(RecordText, *RecordPath);
		};
	}
}

FString FSKKBRecordQueue::DefaultRoot()
{
	return FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("SeikanKyubin"), TEXT("RecordQueue"));
}

bool FSKKBRecordQueue::Scan(TMap<FString, FRecordGroup>& RecordGroups, const FString& RecordOnlyId,
	TArray<FString>* RecordLegacy) const
{
	for (bool bRecordArchive : {false, true})
	{
		const FString RecordDir = bRecordArchive ? GetDroppedDir() : GetPendingDir();
		TArray<FString> RecordNames;
		if (!Ops.List(RecordDir, RecordNames))
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Cannot list queue directory %s"), *RecordDir);
			return false;
		}
		for (const FString& RecordName : RecordNames)
		{
			FString RecordId;
			FRecordVersion RecordFile;
			if (!RecordVersionName(RecordName, RecordId, RecordFile.Sequence))
			{
				if (RecordLegacy && RecordValidId(RecordName.Left(36)))
				{
					const FString RecordSuffix = RecordName.Mid(36);
					if (RecordSuffix.Equals(TEXT(".json"), ESearchCase::CaseSensitive)
						|| RecordSuffix.Equals(TEXT(".json.tmp"), ESearchCase::CaseSensitive)
						|| RecordSuffix.Equals(TEXT(".json.new"), ESearchCase::CaseSensitive))
						RecordLegacy->Add(RecordDir / RecordName);
				}
				continue;
			}
			int64& RecordHigh = RecordHighestSeen.FindOrAdd(RecordId);
			RecordHigh = FMath::Max(RecordHigh, RecordFile.Sequence);
			if (!RecordOnlyId.IsEmpty() && RecordOnlyId != RecordId) continue;

			auto& RecordGroup = RecordGroups.FindOrAdd(RecordId);
			RecordFile.Path = RecordDir / RecordName;
			FString RecordText;
			if (!Ops.ReadText(RecordFile.Path, RecordText))
			{
				RecordGroup.Unknown.Add(RecordFile.Path);
			}
			else if (RecordTryReadPlay(RecordText, RecordId, Environment, bRecordArchive, RecordFile.Play))
			{
				RecordFile.bValid = true;
				if (bRecordArchive) RecordGroup.bDropped = true;
				if (!RecordFile.Play.PlayerId.IsEmpty()) RecordGroup.Codes.Add(RecordFile.Play.PlayerId);
			}
			else
			{
				RecordGroup.Invalid.Add(RecordFile.Path);
			}
			if (!bRecordArchive) RecordGroup.Pending.Add(MoveTemp(RecordFile));
		}
	}
	for (auto& RecordPair : RecordGroups)
	{
		RecordPair.Value.Pending.Sort([](const FRecordVersion& RecordA, const FRecordVersion& RecordB)
		{
			return RecordA.Sequence < RecordB.Sequence;
		});
	}
	return true;
}

bool FSKKBRecordQueue::Prepare(const FSKKBPlayData& RecordPlay, FRecordGroup& RecordGroup, FString& RecordName,
	bool bRecordAcknowledged)
{
	if (RecordPlay.Environment != Environment || !RecordValidPlay(RecordPlay)
		|| (RecordPlay.State == ESKKBPlayState::Done) != bRecordAcknowledged)
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Refusing play %s: invalid fields, state or environment"), *RecordPlay.RequestId);
		return false;
	}
	TMap<FString, FRecordGroup> RecordGroups;
	if (!Scan(RecordGroups, RecordPlay.RequestId)) return false;
	RecordGroup = MoveTemp(RecordGroups.FindOrAdd(RecordPlay.RequestId));
	int64& RecordHigh = RecordHighestSeen.FindOrAdd(RecordPlay.RequestId);
	if (RecordHigh >= 999999999999999999LL)
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Queue sequence exhausted request_id=%s"), *RecordPlay.RequestId);
		return false;
	}
	RecordName = FString::Printf(TEXT("%s.%lld.json"), *RecordPlay.RequestId, ++RecordHigh);
	return true;
}

bool FSKKBRecordQueue::DeleteVersion(const FString& RecordPath) const
{
	if (Ops.Delete(RecordPath))
	{
		return true;
	}
	UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot delete queue version %s"), *RecordPath);
	return false;
}

void FSKKBRecordQueue::CleanOlder(const FRecordGroup& RecordGroup, int64 RecordBefore) const
{
	if (!RecordGroup.Unknown.IsEmpty()) return;
	for (const auto& RecordFile : RecordGroup.Pending)
	{
		if (RecordFile.bValid && !RecordFile.IsDone() && RecordFile.Sequence < RecordBefore
			&& !DeleteVersion(RecordFile.Path))
		{
			break;
		}
	}
}

void FSKKBRecordQueue::CleanDropped(const FRecordGroup& RecordGroup) const
{
	for (const auto& RecordFile : RecordGroup.Pending)
	{
		DeleteVersion(RecordFile.Path);
	}
}

bool FSKKBRecordQueue::SavePending(const FSKKBPlayData& Play)
{
	FRecordGroup RecordGroup;
	FString RecordName;
	if (!Prepare(Play, RecordGroup, RecordName)) return false;
	const auto* RecordBest = RecordGroup.Authority();
	if (RecordGroup.bDropped || (RecordBest && RecordBest->IsDone()))
	{
		UE_LOG(LogSKKBRecord, Warning, TEXT("Skipping terminal request_id=%s"), *Play.RequestId);
		return false;
	}
	if (!Ops.WriteText(GetPendingDir() / RecordName, RecordSerializePlay(Play, nullptr))) return false;
	CleanOlder(RecordGroup, MAX_int64);
	return true;
}

bool FSKKBRecordQueue::MoveToDropped(const FSKKBPlayData& Play, const FString& ServerError)
{
	FRecordGroup RecordGroup;
	FString RecordName;
	if (!Prepare(Play, RecordGroup, RecordName)
		|| !Ops.WriteText(GetDroppedDir() / RecordName, RecordSerializePlay(Play, &ServerError))) return false;
	CleanDropped(RecordGroup);
	return true;
}

bool FSKKBRecordQueue::Retire(const FString& RecordId, const FRecordGroup& RecordGroup) const
{
	const auto* RecordBest = RecordGroup.Authority();
	// Keep the best copy (even a live one after a failed marker write) through every earlier failure.
	for (bool bRecordDone : {false, true})
	{
		for (const auto& RecordFile : RecordGroup.Pending)
		{
			if (&RecordFile != RecordBest && RecordFile.IsDone() == bRecordDone
				&& !DeleteVersion(RecordFile.Path)) return false;
		}
	}

	TArray<FString> RecordNames;
	bool bRecordVerified = Ops.List(GetPendingDir(), RecordNames);
	bool bRecordFound = false;
	for (const FString& RecordName : RecordNames)
	{
		FString RecordOtherId;
		int64 RecordSeq;
		if (!RecordVersionName(RecordName, RecordOtherId, RecordSeq) || RecordOtherId != RecordId) continue;
		int64& RecordHigh = RecordHighestSeen.FindOrAdd(RecordId);
		RecordHigh = FMath::Max(RecordHigh, RecordSeq);
		if (RecordBest && RecordBest->Sequence == RecordSeq) bRecordFound = true;
		else bRecordVerified = false;
	}
	if (!bRecordVerified || (RecordBest && !bRecordFound))
	{
		UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot verify retirement request_id=%s"), *RecordId);
		return false;
	}
	return !RecordBest || DeleteVersion(RecordBest->Path);
}

ESKKBRetireResult FSKKBRecordQueue::RetireAcknowledged(const FSKKBPlayData& Play)
{
	FRecordGroup RecordBefore;
	FString RecordName;
	if (!Prepare(Play, RecordBefore, RecordName, true)) return ESKKBRetireResult::AtRisk;
	const int64 RecordAttempt = RecordHighestSeen.FindChecked(Play.RequestId);
	Ops.WriteText(GetPendingDir() / RecordName, RecordSerializePlay(Play, nullptr));

	// A failed flush may still have left a valid marker.
	TMap<FString, FRecordGroup> RecordGroups;
	if (!Scan(RecordGroups, Play.RequestId)) return ESKKBRetireResult::AtRisk;
	const auto& RecordGroup = RecordGroups.FindOrAdd(Play.RequestId);
	const auto* RecordBest = RecordGroup.Authority();
	const auto RecordRemaining = RecordGroup.bDropped || (RecordBest && RecordBest->IsDone())
		? ESKKBRetireResult::MarkerKept : ESKKBRetireResult::AtRisk;
	if (!RecordGroup.Unknown.IsEmpty())
	{
		for (const auto& RecordPath : RecordGroup.Unknown)
		{
			UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot read version %s"), *RecordPath);
		}
		return RecordRemaining;
	}
	if (RecordGroup.bDropped)
	{
		CleanDropped(RecordGroup);
		return ESKKBRetireResult::MarkerKept;
	}
	// A sibling absent from the initial listing makes this scan inconsistent.
	// Keep the marker and let startup recover from a fresh snapshot.
	TSet<int64> RecordKnown;
	for (const auto& RecordFile : RecordBefore.Pending) RecordKnown.Add(RecordFile.Sequence);
	for (const auto& RecordFile : RecordGroup.Pending)
	{
		if (RecordFile.Sequence != RecordAttempt && !RecordKnown.Contains(RecordFile.Sequence))
		{
			UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot verify initial listing request_id=%s"), *Play.RequestId);
			return RecordRemaining;
		}
	}
	if (Retire(Play.RequestId, RecordGroup)) return ESKKBRetireResult::Retired;
	return RecordRemaining;
}

TArray<FSKKBPlayData> FSKKBRecordQueue::LoadPending()
{
	TMap<FString, FRecordGroup> RecordGroups;
	TArray<FString> RecordLegacy;
	if (!Scan(RecordGroups, {}, &RecordLegacy)) return {};
	if (!RecordLegacy.IsEmpty())
	{
		UE_LOG(LogSKKBRecord, Warning, TEXT("Ignoring legacy queue files %s"), *FString::Join(RecordLegacy, TEXT(", ")));
	}
	TArray<FSKKBPlayData> RecordPlays;
	for (const auto& RecordPair : RecordGroups)
	{
		const auto& RecordGroup = RecordPair.Value;
		if (!RecordGroup.Unknown.IsEmpty())
		{
			for (const auto& RecordPath : RecordGroup.Unknown)
			{
				UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot read version %s"), *RecordPath);
			}
			continue;
		}
		if (RecordGroup.bDropped)
		{
			CleanDropped(RecordGroup);
			continue;
		}
		const auto* RecordBest = RecordGroup.Authority();
		if (RecordBest && RecordBest->IsDone())
		{
			Retire(RecordPair.Key, RecordGroup);
			continue;
		}
		for (const auto& RecordPath : RecordGroup.Invalid)
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Skipping invalid queue file %s"), *RecordPath);
		}
		if (RecordBest)
		{
			RecordPlays.Add(RecordBest->Play);
			CleanOlder(RecordGroup, RecordBest->Sequence);
		}
	}
	RecordPlays.Sort([](const FSKKBPlayData& RecordA, const FSKKBPlayData& RecordB)
	{
		return RecordA.CreatedUtc == RecordB.CreatedUtc ? RecordA.RequestId < RecordB.RequestId
			: RecordA.CreatedUtc < RecordB.CreatedUtc;
	});
	return RecordPlays;
}

bool FSKKBRecordQueue::AppendIssuedCode(const FString& Code)
{
	const FString RecordPath = GetIssuedCodesPath();
	bool bRecordOnFreshLine = true;
	TArray<FString> RecordNames;
	if (!Ops.List(EnvironmentDir, RecordNames))
	{
		// The listing could not tell whether the history exists or how it ends. Start with a separator: an
		// empty history line is harmless, a glued code is lost from the history.
		bRecordOnFreshLine = false;
	}
	else if (RecordNames.Contains(FString(RecordQueueCodesFileName)))
	{
		FString RecordExisting;
		if (Ops.ReadText(RecordPath, RecordExisting))
		{
			bRecordOnFreshLine = RecordExisting.IsEmpty()
				|| RecordExisting.EndsWith(TEXT("\n")) || RecordExisting.EndsWith(TEXT("\r"));
		}
		else
		{
			// The history exists but its tail cannot be read (a read may be denied while an append is
			// allowed). Start with a separator: an empty history line is harmless, a glued code is lost.
			bRecordOnFreshLine = false;
		}
	}
	// A torn append can leave the last code without its newline; without one here the next code would be
	// glued to it and lost from the history after a restart.
	const FString RecordLine = bRecordOnFreshLine ? Code : FString(TEXT("\n")) + Code;
	return Ops.AppendLine(RecordPath, RecordLine);
}

bool FSKKBRecordQueue::LoadIssuedCodes(TSet<FString>& OutCodes) const
{
	OutCodes.Reset();
	// The listing decides whether history exists: FileExists collapses a failed attribute query into
	// "missing", which would accept an inaccessible history as empty and keep venue issuance enabled.
	TArray<FString> RecordNames;
	if (!Ops.List(EnvironmentDir, RecordNames))
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Cannot list queue directory %s"), *EnvironmentDir);
		return false;
	}
	if (RecordNames.Contains(FString(RecordQueueCodesFileName)))
	{
		const FString RecordPath = GetIssuedCodesPath();
		FString RecordText;
		if (!Ops.ReadText(RecordPath, RecordText))
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Cannot read issued codes %s"), *RecordPath);
			return false;
		}
		TArray<FString> RecordLines;
		RecordText.ParseIntoArrayLines(RecordLines);
		for (const auto& RecordLine : RecordLines)
		{
			if (!RecordLine.IsEmpty())
			{
				OutCodes.Add(RecordLine);
			}
		}
	}
	TMap<FString, FRecordGroup> RecordGroups;
	if (!Scan(RecordGroups))
	{
		return false;
	}
	for (const auto& RecordPair : RecordGroups)
	{
		for (const auto& RecordCode : RecordPair.Value.Codes)
		{
			OutCodes.Add(RecordCode);
		}
	}
	return true;
}

FString FSKKBRecordQueue::GetEnvironmentDir() const
{
	return EnvironmentDir;
}

FString FSKKBRecordQueue::GetPendingDir() const
{
	return FPaths::Combine(EnvironmentDir, RecordQueuePendingFolder);
}

FString FSKKBRecordQueue::GetDroppedDir() const
{
	return FPaths::Combine(EnvironmentDir, RecordQueueDroppedFolder);
}

FString FSKKBRecordQueue::GetIssuedCodesPath() const
{
	return FPaths::Combine(EnvironmentDir, RecordQueueCodesFileName);
}
