#include "Record/SKKBRecordProtocol.h"

#include "Policies/CondensedJsonPrintPolicy.h"
#include "Record/SKKBRecordCodes.h"
#include "Serialization/JsonSerializer.h"

namespace SKKBRecordProtocol
{
	FString NewRequestId()
	{
		return FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
	}

	FString FormatPlayedAt(const FDateTime& Utc)
	{
		return Utc.ToIso8601();
	}

	int32 ToApiInt(double Value)
	{
		if (FMath::IsNaN(Value) || Value <= 0)
		{
			return 0;
		}
		if (!FMath::IsFinite(Value))
		{
			return MAX_int32;
		}
		// Match the float precision of FHudFormat::Score before flooring.
		const double RecordFloored = FMath::FloorToDouble(static_cast<double>(static_cast<float>(Value)));
		return static_cast<int32>(FMath::Clamp(RecordFloored, 0.0, static_cast<double>(MAX_int32)));
	}

	FString ScoreBody(const FSKKBPlayData& Play)
	{
		FString RecordBody;
		const auto RecordWriter = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&RecordBody);
		RecordWriter->WriteObjectStart();
		RecordWriter->WriteValue(TEXT("score"), Play.Score);
		RecordWriter->WriteValue(TEXT("max_combo"), Play.MaxCombo);
		RecordWriter->WriteValue(TEXT("duration_s"), Play.DurationS);
		RecordWriter->WriteValue(TEXT("request_id"), Play.RequestId);
		if (!Play.PlayerId.IsEmpty())
		{
			RecordWriter->WriteValue(TEXT("player_id"), Play.PlayerId);
			RecordWriter->WriteValue(TEXT("datetime"), FormatPlayedAt(Play.PlayedAtUtc));
		}
		RecordWriter->WriteObjectEnd();
		RecordWriter->Close();
		return RecordBody;
	}

	bool IsJsonContentType(const FString& ContentType)
	{
		FString RecordType = ContentType;
		int32 RecordSeparator;
		if (RecordType.FindChar(TEXT(';'), RecordSeparator))
		{
			RecordType.LeftInline(RecordSeparator);
		}
		RecordType.TrimStartAndEndInline();
		return RecordType.Equals(TEXT("application/json"), ESearchCase::IgnoreCase);
	}

	ESKKBResponseKind Classify(const FSKKBHttpResult& Result)
	{
		if (!Result.bConnected || Result.bTimedOut)
		{
			return ESKKBResponseKind::Transient;
		}
		if (Result.Status >= 200 && Result.Status < 300)
		{
			return IsJsonContentType(Result.ContentType) ? ESKKBResponseKind::Success : ESKKBResponseKind::Transient;
		}
		if (Result.Status >= 400 && Result.Status < 500)
		{
			if (!IsJsonContentType(Result.ContentType))
			{
				return ESKKBResponseKind::ConfigError;
			}
			// Only a JSON 400 or 409 rejects the play (api.ja.md: do not retry those automatically). 401 and 403
			// are access problems, a JSON 404 is a configuration error by ruling, and any other JSON 4xx means the
			// request may work later.
			if (Result.Status == 400 || Result.Status == 409)
			{
				return ESKKBResponseKind::Rejected;
			}
			if (Result.Status == 401 || Result.Status == 403)
			{
				return ESKKBResponseKind::ConfigError;
			}
			if (Result.Status == 404)
			{
				return ESKKBResponseKind::NotFound;
			}
			return ESKKBResponseKind::Transient;
		}
		return ESKKBResponseKind::Transient;
	}

	// UE's TryGet helpers can coerce strings to numbers and round fractions to integers.
	static bool RecordInteger(const FJsonObject& RecordObject, const TCHAR* RecordKey, int32& RecordOut)
	{
		double RecordNumber;
		if (!RecordObject.HasTypedField<EJson::Number>(RecordKey) || !RecordObject.TryGetNumberField(RecordKey, RecordNumber)
			|| RecordNumber < MIN_int32 || RecordNumber > MAX_int32 || FMath::FloorToDouble(RecordNumber) != RecordNumber)
		{
			return false;
		}
		RecordOut = static_cast<int32>(RecordNumber);
		return true;
	}

	static bool RecordString(const FJsonObject& RecordObject, const TCHAR* RecordKey, FString& RecordOut)
	{
		return RecordObject.HasTypedField<EJson::String>(RecordKey) && RecordObject.TryGetStringField(RecordKey, RecordOut);
	}

	// The response datetime is exactly "YYYY-MM-DDTHH:MM:SS(.f{1,9})?Z" in UTC. UE's parser also accepts a
	// date-only value, any date separator and anything after the Z, so the whole shape is checked character by
	// character; FDateTime::ParseIso8601 then rejects impossible values such as February 30th or hour 24.
	static bool RecordIsIso8601(const FString& RecordText)
	{
		const TCHAR* const RecordSecondsTemplate = TEXT("nnnn-nn-nnTnn:nn:nn");
		const int32 RecordSecondsLength = FCString::Strlen(RecordSecondsTemplate);
		const int32 RecordLength = RecordText.Len();
		if (RecordLength < RecordSecondsLength + 1)
		{
			return false;
		}
		for (int32 RecordIndex = 0; RecordIndex < RecordSecondsLength; ++RecordIndex)
		{
			const TCHAR RecordChar = RecordText[RecordIndex];
			const TCHAR RecordExpected = RecordSecondsTemplate[RecordIndex];
			if (RecordExpected == TEXT('n'))
			{
				if (RecordChar < TEXT('0') || RecordChar > TEXT('9'))
				{
					return false;
				}
			}
			else if (RecordChar != RecordExpected)
			{
				return false;
			}
		}
		int32 RecordIndex = RecordSecondsLength;
		if (RecordText[RecordIndex] == TEXT('.'))
		{
			++RecordIndex;
			const int32 RecordFractionStart = RecordIndex;
			while (RecordIndex < RecordLength && RecordText[RecordIndex] >= TEXT('0') && RecordText[RecordIndex] <= TEXT('9'))
			{
				++RecordIndex;
			}
			const int32 RecordFractionDigits = RecordIndex - RecordFractionStart;
			if (RecordFractionDigits < 1 || RecordFractionDigits > 9)
			{
				return false;
			}
		}
		if (RecordIndex != RecordLength - 1 || RecordText[RecordIndex] != TEXT('Z'))
		{
			return false;
		}
		FDateTime RecordParsed;
		return FDateTime::ParseIso8601(*RecordText, RecordParsed);
	}

	bool ParseScoreResponse(const FString& Body, FSKKBScoreResponse& Out)
	{
		TSharedPtr<FJsonObject> RecordObject;
		FSKKBScoreResponse RecordScore;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), RecordObject) || !RecordObject.IsValid()
			|| !RecordString(*RecordObject, TEXT("player_id"), RecordScore.PlayerId)
			|| !SKKBRecordCodes::IsValidPlayerCode(RecordScore.PlayerId)
			|| !RecordInteger(*RecordObject, TEXT("rank"), RecordScore.Rank)
			|| !RecordInteger(*RecordObject, TEXT("total"), RecordScore.Total)
			// The contract's rank is one-based among the total records. POST datetime stays optional.
			|| RecordScore.Rank < 1 || RecordScore.Total < RecordScore.Rank)
		{
			return false;
		}
		if (RecordObject->HasField(TEXT("datetime")))
		{
			FString RecordDatetime;
			if (!RecordString(*RecordObject, TEXT("datetime"), RecordDatetime) || !RecordIsIso8601(RecordDatetime))
			{
				return false;
			}
			RecordScore.PlayedAt = RecordDatetime;
		}
		Out = MoveTemp(RecordScore);
		return true;
	}

	bool ParseRankings(const FString& Body, TArray<FSKKBRankingEntry>& Out)
	{
		TArray<TSharedPtr<FJsonValue>> RecordValues;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), RecordValues))
		{
			return false;
		}
		TArray<FSKKBRankingEntry> RecordEntries;
		RecordEntries.Reserve(RecordValues.Num());
		for (const auto& RecordValue : RecordValues)
		{
			if (RecordValue->Type != EJson::Object)
			{
				return false;
			}
			const FJsonObject& RecordObject = *RecordValue->AsObject();
			auto& RecordEntry = RecordEntries.AddDefaulted_GetRef();
			if (!RecordString(RecordObject, TEXT("player_id"), RecordEntry.PlayerId)
				|| !SKKBRecordCodes::IsValidPlayerCode(RecordEntry.PlayerId)
				|| !RecordInteger(RecordObject, TEXT("score"), RecordEntry.Score) || RecordEntry.Score < 0
				|| !RecordInteger(RecordObject, TEXT("max_combo"), RecordEntry.MaxCombo) || RecordEntry.MaxCombo < 0
				|| !RecordInteger(RecordObject, TEXT("rank"), RecordEntry.Rank) || RecordEntry.Rank < 1
				|| !RecordString(RecordObject, TEXT("datetime"), RecordEntry.PlayedAt)
				|| !RecordIsIso8601(RecordEntry.PlayedAt))
			{
				return false;
			}
		}
		Out = MoveTemp(RecordEntries);
		return true;
	}

	FString ServerError(const FString& Body)
	{
		FString RecordError;
		TSharedPtr<FJsonObject> RecordObject;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), RecordObject))
		{
			RecordString(*RecordObject, TEXT("error"), RecordError);
		}
		return RecordError;
	}

	FString CardUrl(const FString& Template, const FString& Code)
	{
		return Template.Replace(TEXT("{PLAY_CODE}"), *Code, ESearchCase::CaseSensitive);
	}

	TOptional<double> ClockSkewSeconds(const FString& DateHeader, const FDateTime& LocalUtc)
	{
		FDateTime RecordServerUtc;
		if (!FDateTime::ParseHttpDate(DateHeader, RecordServerUtc))
		{
			return {};
		}
		return (LocalUtc - RecordServerUtc).GetTotalSeconds();
	}
}
