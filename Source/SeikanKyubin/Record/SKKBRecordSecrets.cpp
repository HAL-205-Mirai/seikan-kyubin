#include "Record/SKKBRecordSecrets.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Record/SKKBRecordSettings.h"

namespace
{
	/** The only whitespace the secrets parser trims: space (U+0020) and tab (U+0009). */
	bool RecordIsSpaceOrTab(const TCHAR RecordChar)
	{
		return RecordChar == TEXT(' ') || RecordChar == TEXT('\t');
	}

	void RecordTrimStart(FString& RecordText)
	{
		int32 RecordStart = 0;
		while (RecordStart < RecordText.Len() && RecordIsSpaceOrTab(RecordText[RecordStart]))
		{
			++RecordStart;
		}
		if (RecordStart > 0)
		{
			RecordText.RightChopInline(RecordStart);
		}
	}

	void RecordTrimEnd(FString& RecordText)
	{
		int32 RecordEnd = RecordText.Len();
		while (RecordEnd > 0 && RecordIsSpaceOrTab(RecordText[RecordEnd - 1]))
		{
			--RecordEnd;
		}
		if (RecordEnd < RecordText.Len())
		{
			RecordText.LeftInline(RecordEnd);
		}
	}
}

bool SKKBRecordSecrets::Parse(const FString& IniText, FSKKBRecordSecrets& Out, FString& OutProblem)
{
	OutProblem.Reset();

	FString RecordText = IniText;
	if (!RecordText.IsEmpty() && RecordText[0] == TEXT('\uFEFF'))
	{
		RecordText.RightChopInline(1);
	}

	// The keys are lower case here; the file's keys are compared case-insensitively.
	TMap<FString, FString> RecordValues;
	bool bRecordInSection = false;
	bool bRecordSawSection = false;

	TArray<FString> RecordLines;
	RecordText.ParseIntoArrayLines(RecordLines);
	for (FString RecordLine : RecordLines)
	{
		RecordTrimStart(RecordLine);
		if (RecordLine.IsEmpty())
		{
			continue;
		}
		if (RecordLine[0] == TEXT(';') || RecordLine[0] == TEXT('#'))
		{
			continue;
		}
		if (RecordLine.StartsWith(TEXT("[")) && RecordLine.EndsWith(TEXT("]")))
		{
			const FString RecordSectionName = RecordLine.Mid(1, RecordLine.Len() - 2);
			bRecordInSection = RecordSectionName.Equals(TEXT("RecordServer"), ESearchCase::IgnoreCase);
			bRecordSawSection |= bRecordInSection;
			continue;
		}
		if (!bRecordInSection)
		{
			continue;
		}

		// Only the first '=' separates the key from the value: a secret may contain '='.
		const int32 RecordEqualsAt = RecordLine.Find(TEXT("="));
		if (RecordEqualsAt == INDEX_NONE)
		{
			continue;
		}
		FString RecordKey = RecordLine.Left(RecordEqualsAt);
		RecordTrimStart(RecordKey);
		RecordTrimEnd(RecordKey);
		RecordKey.ToLowerInline();
		FString RecordValue = RecordLine.Mid(RecordEqualsAt + 1);
		RecordTrimStart(RecordValue);
		RecordTrimEnd(RecordValue);
		if (RecordValue.Len() >= 2 && RecordValue[0] == TEXT('"') && RecordValue[RecordValue.Len() - 1] == TEXT('"'))
		{
			RecordValue = RecordValue.Mid(1, RecordValue.Len() - 2);
		}
		RecordValues.Add(RecordKey, RecordValue);
	}

	if (!bRecordSawSection)
	{
		OutProblem = TEXT("no [RecordServer] section");
		return false;
	}

	const FString* RecordEnvironmentValue = RecordValues.Find(TEXT("environment"));
	if (RecordEnvironmentValue == nullptr ||
		(!RecordEnvironmentValue->Equals(TEXT("dev"), ESearchCase::IgnoreCase) &&
		 !RecordEnvironmentValue->Equals(TEXT("prod"), ESearchCase::IgnoreCase)))
	{
		OutProblem = TEXT("Environment must be dev or prod");
		return false;
	}

	const FString* RecordClientId = RecordValues.Find(TEXT("clientid"));
	if (RecordClientId == nullptr || RecordClientId->IsEmpty())
	{
		OutProblem = TEXT("ClientId is empty");
		return false;
	}

	const FString* RecordClientSecret = RecordValues.Find(TEXT("clientsecret"));
	if (RecordClientSecret == nullptr || RecordClientSecret->IsEmpty())
	{
		OutProblem = TEXT("ClientSecret is empty");
		return false;
	}

	Out.Environment = RecordEnvironmentValue->Equals(TEXT("prod"), ESearchCase::IgnoreCase)
		? ESKKBRecordEnvironment::Prod
		: ESKKBRecordEnvironment::Dev;
	Out.ClientId = *RecordClientId;
	Out.ClientSecret = *RecordClientSecret;
	return true;
}

bool SKKBRecordSecrets::Load(const FString& Path, FSKKBRecordSecrets& Out, FString& OutProblem)
{
	FString RecordText;
	if (!FFileHelper::LoadFileToString(RecordText, *Path))
	{
		OutProblem = TEXT("file not found");
		return false;
	}
	return Parse(RecordText, Out, OutProblem);
}

FString SKKBRecordSecrets::DefaultPath()
{
	return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("Secrets.ini"));
}

FSKKBRecordEndpoint SKKBRecordSecrets::ResolveEndpoint(const USKKBRecordSettings& Settings,
	ESKKBRecordEnvironment Environment)
{
	FSKKBRecordEndpoint RecordEndpoint;
	RecordEndpoint.Environment = Environment;
	if (Environment == ESKKBRecordEnvironment::Prod)
	{
		RecordEndpoint.BaseUrl = Settings.ProdBaseUrl;
		RecordEndpoint.CardUrlTemplate = Settings.ProdCardUrlTemplate;
	}
	else
	{
		RecordEndpoint.BaseUrl = Settings.DevBaseUrl;
		RecordEndpoint.CardUrlTemplate = Settings.DevCardUrlTemplate;
	}
	return RecordEndpoint;
}
