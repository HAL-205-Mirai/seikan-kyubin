#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBResultCardWidgetTest
{
	USKKBResultCardWidgetTestDouble* MakeCard()
	{
		USKKBResultCardWidgetTestDouble* Card = NewObject<USKKBResultCardWidgetTestDouble>(GetTransientPackage());
		Card->Assemble();
		return Card;
	}
}

BEGIN_DEFINE_SPEC(FSKKBResultCardWidgetSpec, "SKKB.ResultCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
END_DEFINE_SPEC(FSKKBResultCardWidgetSpec)

void FSKKBResultCardWidgetSpec::Define()
{
	using namespace SKKBResultCardWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
	});

	AfterEach([this]()
	{
		ProfileGuard.Reset();
	});

	Describe("stamp", [this]()
	{
		It("writes the date upper case, the time with JST and the slip number", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampDateTime(FDateTime(2026, 11, 30, 4, 19, 7));
			TestEqual(TEXT("date"), Card->Txt_DateValue->GetText().ToString(), FString(TEXT("MON NOV 30 ")));
			TestEqual(TEXT("time"), Card->Txt_TimeValue->GetText().ToString(), FString(TEXT("04:19 JST")));
			TestEqual(TEXT("slip"), Card->Txt_SlipValue->GetText().ToString(), FString(TEXT("No. 1130-0419")));
		});

		It("stamps the local time without an argument", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Txt_TimeValue->SetText(FText::FromString(TEXT("placeholder")));
			Card->StampTime();
			TestTrue(TEXT("time written"), Card->Txt_TimeValue->GetText().ToString().EndsWith(TEXT(" JST")));
		});

		It("writes the score floored, with thousands separators", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampScore(123456.7);
			TestEqual(TEXT("score"), Card->Txt_ScoreValue->GetText().ToString(), FString(TEXT("123,456")));
		});

		It("does nothing for a part the widget blueprint does not have", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Txt_ScoreValue = nullptr;
			Card->StampScore(1.0);
			Card->Txt_DateValue = nullptr;
			Card->Txt_TimeValue = nullptr;
			Card->Txt_SlipValue = nullptr;
			Card->StampDateTime(FDateTime(2026, 11, 30, 4, 19, 7));
			Card->StampTime();
			TestTrue(TEXT("no crash"), true);
		});
	});

	Describe("theme", [this]()
	{
		It("colours the images from their tokens at pre-construct, which is all the designer runs", [this]()
		{
			const FLinearColor Pink(1.f, 0.1f, 0.5f, 1.f);
			const FLinearColor Green(0.1f, 1.f, 0.2f, 1.f);
			ProfileGuard->Profile->DefaultPalette->Swatches.Ink = Pink;
			ProfileGuard->Profile->DefaultPalette->Swatches.Pop = Green;
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->TearLineColorToken = TEXT("pop");
			Card->RunPreConstruct();
			TestTrue(TEXT("barcode"), Card->Img_Barcode->GetColorAndOpacity().Equals(Pink, 1e-4f));
			TestTrue(TEXT("qr"), Card->Img_Qr->GetColorAndOpacity().Equals(Pink, 1e-4f));
			TestTrue(TEXT("tear line"), Card->Img_TearLine->GetColorAndOpacity().Equals(Green, 1e-4f));
		});

		It("keeps the tokens ink and line by default", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			TestEqual(TEXT("code"), Card->CodeColorToken, FName(TEXT("ink")));
			TestEqual(TEXT("tear line"), Card->TearLineColorToken, FName(TEXT("line")));
		});

#if WITH_METADATA
		It("offers the palette names for both tokens", [this]()
		{
			const UClass* CardClass = USKKBResultCardWidget::StaticClass();
			for (const FName TokenProperty : { GET_MEMBER_NAME_CHECKED(USKKBResultCardWidget, CodeColorToken), GET_MEMBER_NAME_CHECKED(USKKBResultCardWidget, TearLineColorToken) })
			{
				const FString Options = CardClass->FindPropertyByName(TokenProperty)->GetMetaData(TEXT("GetOptions"));
				TestNotNull(*FString::Printf(TEXT("options function of %s"), *TokenProperty.ToString()), Options.IsEmpty() ? nullptr : CardClass->FindFunctionByName(*Options));
			}
		});
#endif

		It("does nothing without the images", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Img_Barcode = nullptr;
			Card->Img_Qr = nullptr;
			Card->Img_TearLine = nullptr;
			Card->ApplyTheme();
			TestTrue(TEXT("no crash"), true);
		});
	});
}

#endif
