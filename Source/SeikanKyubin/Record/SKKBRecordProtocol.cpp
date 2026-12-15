#include "Record/SKKBRecordProtocol.h"

#include "Policies/CondensedJsonPrintPolicy.h"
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
			return Result.Status == 404 ? ESKKBResponseKind::NotFound : ESKKBResponseKind::Rejected;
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

	bool ParseScoreResponse(const FString& Body, FSKKBScoreResponse& Out)
	{
		TSharedPtr<FJsonObject> RecordObject;
		FSKKBScoreResponse RecordScore;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), RecordObject)
			|| !RecordString(*RecordObject, TEXT("player_id"), RecordScore.PlayerId) || RecordScore.PlayerId.IsEmpty()
			|| !RecordInteger(*RecordObject, TEXT("rank"), RecordScore.Rank)
			|| !RecordInteger(*RecordObject, TEXT("total"), RecordScore.Total))
		{
			return false;
		}
		RecordString(*RecordObject, TEXT("datetime"), RecordScore.PlayedAt);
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
			if (!RecordString(RecordObject, TEXT("player_id"), RecordEntry.PlayerId) || RecordEntry.PlayerId.IsEmpty()
				|| !RecordInteger(RecordObject, TEXT("score"), RecordEntry.Score)
				|| !RecordInteger(RecordObject, TEXT("max_combo"), RecordEntry.MaxCombo)
				|| !RecordInteger(RecordObject, TEXT("rank"), RecordEntry.Rank)
				|| !RecordString(RecordObject, TEXT("datetime"), RecordEntry.PlayedAt) || RecordEntry.PlayedAt.IsEmpty())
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
