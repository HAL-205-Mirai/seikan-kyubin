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
	const TCHAR* const RecordQueueJsonWildcard = TEXT("*.json");
	const TCHAR* const RecordQueueTempWildcard = TEXT("*.json.tmp");
	const TCHAR* const RecordQueueJsonSuffix = TEXT(".json");
	const TCHAR* const RecordQueueTempSuffix = TEXT(".json.tmp");
	const TCHAR* const RecordQueueStagingSuffix = TEXT(".json.new");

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

	void RecordLogInvalidFile(const FString& FileName, const FString& Reason)
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("Skipping invalid queue file %s: %s"), *FileName, *Reason);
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

	/** Parses and validates one queue file; false fills OutReason and leaves OutPlay untouched. */
	bool RecordTryReadPlay(const FString& Text, const FString& FileRequestId,
		ESKKBRecordEnvironment ExpectedEnvironment, FSKKBPlayData& OutPlay, FString& OutReason)
	{
		OutReason.Reset();

		TSharedPtr<FJsonObject> RecordObject;
		const TSharedRef<TJsonReader<TCHAR>> RecordReader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (!FJsonSerializer::Deserialize(RecordReader, RecordObject,
			FJsonSerializer::EFlags::StoreNumbersAsStrings) || !RecordObject.IsValid())
		{
			OutReason = TEXT("not valid JSON");
			return false;
		}

		FString RecordRequestId;
		if (!RecordObject->TryGetStringField(TEXT("request_id"), RecordRequestId) || RecordRequestId.IsEmpty())
		{
			OutReason = TEXT("request_id is missing or empty");
			return false;
		}
		if (!RecordRequestId.Equals(FileRequestId, ESearchCase::CaseSensitive))
		{
			OutReason = TEXT("request_id does not match the file name");
			return false;
		}

		FString RecordEnvironmentText;
		if (!RecordObject->TryGetStringField(TEXT("env"), RecordEnvironmentText) ||
			!RecordEnvironmentText.Equals(LexToString(ExpectedEnvironment), ESearchCase::CaseSensitive))
		{
			OutReason = TEXT("env does not match this queue");
			return false;
		}

		FString RecordStateText;
		ESKKBPlayState RecordState = ESKKBPlayState::Submitting;
		if (!RecordObject->TryGetStringField(TEXT("state"), RecordStateText) ||
			!RecordTryParseState(RecordStateText, RecordState))
		{
			OutReason = TEXT("state is not submitting, queued or done");
			return false;
		}

		FString RecordDatetimeText;
		FDateTime RecordPlayedAtUtc;
		if (!RecordObject->TryGetStringField(TEXT("datetime"), RecordDatetimeText) ||
			!FDateTime::ParseIso8601(*RecordDatetimeText, RecordPlayedAtUtc))
		{
			OutReason = TEXT("datetime is not ISO 8601");
			return false;
		}

		FString RecordCreatedUtcText;
		FDateTime RecordCreatedUtc;
		if (!RecordObject->TryGetStringField(TEXT("created_utc"), RecordCreatedUtcText) ||
			!FDateTime::ParseIso8601(*RecordCreatedUtcText, RecordCreatedUtc))
		{
			OutReason = TEXT("created_utc is not ISO 8601");
			return false;
		}

		int32 RecordScore = 0;
		if (!RecordTryGetNonNegativeInt(RecordObject, TEXT("score"), RecordScore))
		{
			OutReason = TEXT("score is not a non-negative integer");
			return false;
		}

		int32 RecordMaxCombo = 0;
		if (!RecordTryGetNonNegativeInt(RecordObject, TEXT("max_combo"), RecordMaxCombo))
		{
			OutReason = TEXT("max_combo is not a non-negative integer");
			return false;
		}

		FString RecordPlayerId;
		const bool bRecordHasPlayerId = RecordObject->TryGetStringField(TEXT("player_id"), RecordPlayerId);
		if (RecordState == ESKKBPlayState::Queued &&
			(!bRecordHasPlayerId || !SKKBRecordCodes::IsValidVenueCode(RecordPlayerId)))
		{
			OutReason = TEXT("queued play has no valid player_id");
			return false;
		}
		if (RecordState == ESKKBPlayState::Submitting && RecordObject->HasField(TEXT("player_id")))
		{
			OutReason = TEXT("submitting play has a player_id");
			return false;
		}

		OutPlay.RequestId = RecordRequestId;
		OutPlay.Environment = ExpectedEnvironment;
		OutPlay.State = RecordState;
		OutPlay.Score = RecordScore;
		OutPlay.MaxCombo = RecordMaxCombo;
		OutPlay.PlayedAtUtc = RecordPlayedAtUtc;
		OutPlay.CreatedUtc = RecordCreatedUtc;
		OutPlay.PlayerId = bRecordHasPlayerId ? RecordPlayerId : FString();
		OutPlay.Attempts = 0;
		OutPlay.LastError.Reset();
		int32 RecordAttempts = 0;
		if (RecordObject->TryGetNumberField(TEXT("attempts"), RecordAttempts) && RecordAttempts >= 0)
		{
			OutPlay.Attempts = RecordAttempts;
		}
		FString RecordLastError;
		if (RecordObject->TryGetStringField(TEXT("last_error"), RecordLastError))
		{
			OutPlay.LastError = RecordLastError;
		}
		return true;
	}
}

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
			return FFileHelper::SaveStringToFile(RecordText, *RecordPath,
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		};
	}
	if (!Ops.Replace)
	{
		Ops.Replace = [](const FString& RecordFrom, const FString& RecordTo)
		{
#if PLATFORM_WINDOWS
			return ::MoveFileExW(*RecordFrom, *RecordTo,
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
			// rename() on Unix replaces the target atomically and leaves it alone on failure. Do not use
			// IFileManager::Move: it deletes the target first and retries with a sleep.
			return FPlatformFileManager::Get().GetPlatformFile().MoveFile(*RecordTo, *RecordFrom);
#endif
		};
	}
	if (!Ops.Delete)
	{
		Ops.Delete = [](const FString& RecordPath)
		{
			return IFileManager::Get().Delete(*RecordPath, false, false, true);
		};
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

bool FSKKBRecordQueue::SavePending(const FSKKBPlayData& Play)
{
	if (IsWrongEnvironment(Play))
	{
		return false;
	}
	const FString RecordTempPath = GetPendingTempPath(Play.RequestId);
	const FString RecordFinalPath = GetPendingPath(Play.RequestId);
	const FString RecordJson = RecordSerializePlay(Play, nullptr);
	if (!IFileManager::Get().FileExists(*RecordTempPath))
	{
		// Nothing to preserve: the temp itself stages the first copy.
		if (!Ops.WriteText(RecordTempPath, RecordJson))
		{
			Ops.Delete(RecordTempPath);
			return false;
		}
	}
	else
	{
		// A complete temp left by an earlier failed save is the only copy of that play. Stage the new copy
		// under a different name and retire the old temp only once the new copy is complete.
		const FString RecordStagingPath = GetPendingStagingPath(Play.RequestId);
		if (!Ops.WriteText(RecordStagingPath, RecordJson))
		{
			Ops.Delete(RecordStagingPath);
			return false;
		}
		if (!Ops.Replace(RecordStagingPath, RecordTempPath))
		{
			Ops.Delete(RecordStagingPath);
			return false;
		}
	}
	if (!Ops.Replace(RecordTempPath, RecordFinalPath))
	{
		// Keep the temp: a platform whose move is not atomic can have removed the final file, and the
		// next load promotes the temp. Deleting it here would lose the last copy.
		return false;
	}
	return true;
}

bool FSKKBRecordQueue::RemovePending(const FString& RequestId)
{
	// A recovery temp left by a failed save must not be promoted after the play is removed.
	if (!RetirePendingTemp(RequestId))
	{
		return false;
	}
	return Ops.Delete(GetPendingPath(RequestId));
}

bool FSKKBRecordQueue::MoveToDropped(const FSKKBPlayData& Play, const FString& ServerError)
{
	if (IsWrongEnvironment(Play))
	{
		return false;
	}
	const FString RecordTempPath = GetDroppedTempPath(Play.RequestId);
	const FString RecordFinalPath = GetDroppedPath(Play.RequestId);
	FString RecordServerError = ServerError;
	if (!Ops.WriteText(RecordTempPath, RecordSerializePlay(Play, &RecordServerError)))
	{
		Ops.Delete(RecordTempPath);
		return false;
	}
	if (!Ops.Replace(RecordTempPath, RecordFinalPath))
	{
		Ops.Delete(RecordTempPath);
		return false;
	}
	// The dropped file is the safe copy now; a failed delete here is recovered on the next load.
	Ops.Delete(GetPendingPath(Play.RequestId));
	return true;
}

TArray<FSKKBPlayData> FSKKBRecordQueue::LoadPending()
{
	TArray<FSKKBPlayData> RecordPlays;
	const FString RecordPendingDir = GetPendingDir();
	const FString RecordDroppedDir = GetDroppedDir();

	// Complete files first: a tmp promoted while walking the list must not be seen twice.
	TArray<FString> RecordJsonNames;
	IFileManager::Get().FindFiles(RecordJsonNames, *FPaths::Combine(RecordPendingDir, RecordQueueJsonWildcard),
		true, false);
	for (const FString& RecordJsonName : RecordJsonNames)
	{
		const FString RecordPath = FPaths::Combine(RecordPendingDir, RecordJsonName);
		const FString RecordFileRequestId = FPaths::GetBaseFilename(RecordJsonName);

		FString RecordText;
		if (!FFileHelper::LoadFileToString(RecordText, *RecordPath))
		{
			RecordLogInvalidFile(RecordJsonName, TEXT("could not be read"));
			continue;
		}

		FSKKBPlayData RecordPlay;
		FString RecordReason;
		if (!RecordTryReadPlay(RecordText, RecordFileRequestId, Environment, RecordPlay, RecordReason))
		{
			RecordLogInvalidFile(RecordJsonName, RecordReason);
			continue;
		}
		if (RecordPlay.State == ESKKBPlayState::Done)
		{
			// Retire a stale temp before the done marker disappears. Afterwards the temp would look like
			// an orphan, be promoted, get a venue code and supersede the play the server already has.
			if (!RetirePendingTemp(RecordPlay.RequestId))
			{
				continue;
			}
			Ops.Delete(RecordPath);
			continue;
		}
		if (IFileManager::Get().FileExists(*FPaths::Combine(RecordDroppedDir,
			RecordPlay.RequestId + RecordQueueJsonSuffix)))
		{
			Ops.Delete(RecordPath);
			continue;
		}
		RecordPlays.Add(RecordPlay);
	}

	// A lone, valid tmp is the file a crash left just before the replace; promote it and use it.
	TArray<FString> RecordTempNames;
	IFileManager::Get().FindFiles(RecordTempNames, *FPaths::Combine(RecordPendingDir, RecordQueueTempWildcard),
		true, false);
	for (const FString& RecordTempName : RecordTempNames)
	{
		const FString RecordTempPath = FPaths::Combine(RecordPendingDir, RecordTempName);
		const FString RecordFileRequestId = RecordTempName.LeftChop(FCString::Strlen(RecordQueueTempSuffix));
		const FString RecordFinalPath = FPaths::Combine(RecordPendingDir,
			RecordFileRequestId + RecordQueueJsonSuffix);
		if (IFileManager::Get().FileExists(*RecordFinalPath))
		{
			Ops.Delete(RecordTempPath);
			continue;
		}

		FString RecordText;
		if (!FFileHelper::LoadFileToString(RecordText, *RecordTempPath))
		{
			RecordLogInvalidFile(RecordTempName, TEXT("could not be read"));
			continue;
		}

		FSKKBPlayData RecordPlay;
		FString RecordReason;
		if (!RecordTryReadPlay(RecordText, RecordFileRequestId, Environment, RecordPlay, RecordReason))
		{
			RecordLogInvalidFile(RecordTempName, RecordReason);
			continue;
		}
		if (RecordPlay.State == ESKKBPlayState::Done)
		{
			Ops.Delete(RecordTempPath);
			continue;
		}
		if (IFileManager::Get().FileExists(*FPaths::Combine(RecordDroppedDir,
			RecordPlay.RequestId + RecordQueueJsonSuffix)))
		{
			Ops.Delete(RecordTempPath);
			continue;
		}
		// Hand the play out only once it is committed. Until then the temp is its only copy, and a later
		// save or removal for the same id must not make the caller treat that copy as safe to overwrite.
		if (!Ops.Replace(RecordTempPath, RecordFinalPath))
		{
			continue;
		}
		RecordPlays.Add(RecordPlay);
	}

	RecordPlays.Sort([](const FSKKBPlayData& RecordLeft, const FSKKBPlayData& RecordRight)
	{
		if (RecordLeft.CreatedUtc != RecordRight.CreatedUtc)
		{
			return RecordLeft.CreatedUtc < RecordRight.CreatedUtc;
		}
		return RecordLeft.RequestId.Compare(RecordRight.RequestId, ESearchCase::CaseSensitive) < 0;
	});
	return RecordPlays;
}

bool FSKKBRecordQueue::AppendIssuedCode(const FString& Code)
{
	const FString RecordPath = GetIssuedCodesPath();
	bool bRecordOnFreshLine = true;
	if (IFileManager::Get().FileExists(*RecordPath))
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

TSet<FString> FSKKBRecordQueue::LoadIssuedCodes() const
{
	TSet<FString> RecordCodes;

	FString RecordIssuedText;
	if (FFileHelper::LoadFileToString(RecordIssuedText, *GetIssuedCodesPath()))
	{
		TArray<FString> RecordLines;
		RecordIssuedText.ParseIntoArrayLines(RecordLines);
		for (const FString& RecordLine : RecordLines)
		{
			if (!RecordLine.IsEmpty())
			{
				RecordCodes.Add(RecordLine);
			}
		}
	}

	// A code that is still on disk must not be issued again, whatever state its file is in.
	TArray<FString> RecordFolders;
	RecordFolders.Add(GetPendingDir());
	RecordFolders.Add(GetDroppedDir());
	for (const FString& RecordFolder : RecordFolders)
	{
		TArray<FString> RecordNames;
		IFileManager::Get().FindFiles(RecordNames, *FPaths::Combine(RecordFolder, RecordQueueJsonWildcard),
			true, false);
		IFileManager::Get().FindFiles(RecordNames, *FPaths::Combine(RecordFolder, RecordQueueTempWildcard),
			true, false);
		for (const FString& RecordName : RecordNames)
		{
			FString RecordText;
			if (!FFileHelper::LoadFileToString(RecordText, *FPaths::Combine(RecordFolder, RecordName)))
			{
				continue;
			}
			TSharedPtr<FJsonObject> RecordObject;
			const TSharedRef<TJsonReader<TCHAR>> RecordReader = TJsonReaderFactory<TCHAR>::Create(RecordText);
			if (!FJsonSerializer::Deserialize(RecordReader, RecordObject) || !RecordObject.IsValid())
			{
				continue;
			}
			FString RecordPlayerId;
			if (RecordObject->TryGetStringField(TEXT("player_id"), RecordPlayerId) && !RecordPlayerId.IsEmpty())
			{
				RecordCodes.Add(RecordPlayerId);
			}
		}
	}
	return RecordCodes;
}

FString FSKKBRecordQueue::GetEnvironmentDir() const
{
	return EnvironmentDir;
}

bool FSKKBRecordQueue::IsWrongEnvironment(const FSKKBPlayData& Play) const
{
	if (Play.Environment == Environment)
	{
		return false;
	}
	UE_LOG(LogSKKBRecord, Error, TEXT("Refusing play %s: its environment %s is not this queue's %s"),
		*Play.RequestId, LexToString(Play.Environment), LexToString(Environment));
	return true;
}

bool FSKKBRecordQueue::RetirePendingTemp(const FString& RequestId)
{
	const FString RecordTempPath = GetPendingTempPath(RequestId);
	if (!IFileManager::Get().FileExists(*RecordTempPath))
	{
		return true;
	}
	return Ops.Delete(RecordTempPath);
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

FString FSKKBRecordQueue::GetPendingPath(const FString& RequestId) const
{
	return FPaths::Combine(GetPendingDir(), RequestId + RecordQueueJsonSuffix);
}

FString FSKKBRecordQueue::GetPendingTempPath(const FString& RequestId) const
{
	return FPaths::Combine(GetPendingDir(), RequestId + RecordQueueTempSuffix);
}

FString FSKKBRecordQueue::GetPendingStagingPath(const FString& RequestId) const
{
	return FPaths::Combine(GetPendingDir(), RequestId + RecordQueueStagingSuffix);
}

FString FSKKBRecordQueue::GetDroppedPath(const FString& RequestId) const
{
	return FPaths::Combine(GetDroppedDir(), RequestId + RecordQueueJsonSuffix);
}

FString FSKKBRecordQueue::GetDroppedTempPath(const FString& RequestId) const
{
	return FPaths::Combine(GetDroppedDir(), RequestId + RecordQueueTempSuffix);
}
