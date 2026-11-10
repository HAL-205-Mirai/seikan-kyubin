#include "Misc/AutomationTest.h"
#include "Flight/UI/FlightText.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightTextSpec, "SKKB.Flight.UI.FlightText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFlightTextSpec)

void FFlightTextSpec::Define()
{
	It("has a non-empty string for every id in both languages", [this]()
	{
		for (int32 Index = 0; Index < static_cast<int32>(EFlightText::Count); ++Index)
		{
			const EFlightText Id = static_cast<EFlightText>(Index);
			TestFalse(*FString::Printf(TEXT("English %d"), Index), FlightText::Get(Id, EFlightLanguage::English).IsEmpty());
			TestFalse(*FString::Printf(TEXT("Japanese %d"), Index), FlightText::Get(Id, EFlightLanguage::Japanese).IsEmpty());
		}
	});

	It("speaks English and Japanese", [this]()
	{
		TestEqual(TEXT("en paused"), FlightText::Get(EFlightText::Paused, EFlightLanguage::English), FString(TEXT("PAUSED")));
		TestEqual(TEXT("ja paused"), FlightText::Get(EFlightText::Paused, EFlightLanguage::Japanese), FString(TEXT("一時停止")));
		TestEqual(TEXT("en language"), FlightText::Get(EFlightText::Language, EFlightLanguage::English), FString(TEXT("Language")));
		TestEqual(TEXT("ja language"), FlightText::Get(EFlightText::Language, EFlightLanguage::Japanese), FString(TEXT("言語")));
		TestEqual(TEXT("en resume"), FlightText::Get(EFlightText::Resume, EFlightLanguage::English), FString(TEXT("RESUME")));
		TestEqual(TEXT("ja resume"), FlightText::Get(EFlightText::Resume, EFlightLanguage::Japanese), FString(TEXT("再開")));
	});

	It("names the languages", [this]()
	{
		TestEqual(TEXT("english"), FlightText::LanguageName(EFlightLanguage::English), FString(TEXT("English")));
		TestEqual(TEXT("japanese"), FlightText::LanguageName(EFlightLanguage::Japanese), FString(TEXT("日本語")));
	});

	It("uses Japanese only for a Japanese system language", [this]()
	{
		for (const TCHAR* Culture : { TEXT("ja"), TEXT("ja-JP"), TEXT("JA-jp"), TEXT("ja_JP") })
		{
			TestTrue(Culture, FlightText::FromCulture(Culture) == EFlightLanguage::Japanese);
		}
		for (const TCHAR* Culture : { TEXT("en-US"), TEXT("zh-Hans"), TEXT("jam"), TEXT("") })
		{
			TestTrue(*FString::Printf(TEXT("'%s'"), Culture), FlightText::FromCulture(Culture) == EFlightLanguage::English);
		}
	});
}

#endif
