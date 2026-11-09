#include "Flight/UI/FlightText.h"

namespace
{
	struct FTextEntry
	{
		EFlightText Id;
		const TCHAR* English;
		const TCHAR* Japanese;
	};

	const FTextEntry TextTable[] = {
		{ EFlightText::Paused, TEXT("PAUSED"), TEXT("一時停止") },
		{ EFlightText::Language, TEXT("Language"), TEXT("言語") },
		{ EFlightText::Resume, TEXT("RESUME"), TEXT("再開") },
	};
	static_assert(UE_ARRAY_COUNT(TextTable) == static_cast<int32>(EFlightText::Count), "one TextTable entry per EFlightText");

	const TCHAR* Pick(EFlightLanguage Language, const TCHAR* English, const TCHAR* Japanese)
	{
		return Language == EFlightLanguage::Japanese ? Japanese : English;
	}
}

FString FlightText::Get(EFlightText Id, EFlightLanguage Language)
{
	for (const FTextEntry& Entry : TextTable)
	{
		if (Entry.Id == Id)
		{
			return Pick(Language, Entry.English, Entry.Japanese);
		}
	}
	return FString();
}

FString FlightText::LanguageName(EFlightLanguage Language)
{
	return Language == EFlightLanguage::Japanese ? TEXT("日本語") : TEXT("English");
}

EFlightLanguage FlightText::FromCulture(const FString& CultureName)
{
	const bool bJapanese = CultureName.Equals(TEXT("ja"), ESearchCase::IgnoreCase)
		|| CultureName.StartsWith(TEXT("ja-"), ESearchCase::IgnoreCase)
		|| CultureName.StartsWith(TEXT("ja_"), ESearchCase::IgnoreCase);
	return bJapanese ? EFlightLanguage::Japanese : EFlightLanguage::English;
}
