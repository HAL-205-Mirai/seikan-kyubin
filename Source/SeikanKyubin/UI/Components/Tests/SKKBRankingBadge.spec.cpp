#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "UI/Components/SKKBRankingBadgeWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBRankingBadgeTest, "SKKB.UI.RankingBadge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSKKBRankingBadgeTest::RunTest(const FString& Parameters)
{
	UClass* RowClass = LoadClass<USKKBSettingRowWidget>(nullptr, TEXT("/Game/UI/Components/WBP_SettingRow.WBP_SettingRow_C"));
	if (!TestNotNull(TEXT("row class"), RowClass))
	{
		return false;
	}
	USKKBSettingRowWidget* Row = NewObject<USKKBSettingRowWidget>(GetTransientPackage(), RowClass);
	Row->Initialize();
	UUserWidget* Badge = Cast<UUserWidget>(Row->GetWidgetFromName(TEXT("RankingBadge")));
	if (!TestNotNull(TEXT("row badge"), Badge))
	{
		return false;
	}
	TestTrue(TEXT("ordinary rows hide the badge"), Badge->GetVisibility() == ESlateVisibility::Collapsed);
	const UOverlaySlot* BadgeSlot = Cast<UOverlaySlot>(Badge->Slot);
	if (TestNotNull(TEXT("row badge slot"), BadgeSlot))
	{
		TestTrue(TEXT("badge aligned to last option"), BadgeSlot->GetHorizontalAlignment() == HAlign_Right
			&& BadgeSlot->GetPadding().Right == 0.f);
	}
	UWidget* Caption = Row->GetWidgetFromName(TEXT("Txt_Caption"));
	if (!TestNotNull(TEXT("caption"), Caption))
	{
		return false;
	}
	const FVector2D OriginalOffset = Caption->GetRenderTransform().Translation;
	UTextBlock* Label = Cast<UTextBlock>(Badge->GetWidgetFromName(TEXT("Txt_Ranking")));
	if (!TestNotNull(TEXT("ranking label"), Label))
	{
		return false;
	}
	for (const float Seconds : { 60.f, 180.f, 300.f })
	{
		Row->ShowRankingBadge(Seconds);
		TestTrue(TEXT("caption stays aligned with buttons"), OriginalOffset.Equals(Caption->GetRenderTransform().Translation));
		TestTrue(TEXT("non-interactive badge"), Badge->GetVisibility() == ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("ranking label"), Label->GetText().ToString(), FString(Seconds == 180.f
			? TEXT("\u30e9\u30f3\u30ad\u30f3\u30b0\u5bfe\u8c61") : TEXT("\u30e9\u30f3\u30ad\u30f3\u30b0\u7121\u52b9")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBRankingLayoutTest, "SKKB.UI.RankingBadgeLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSKKBRankingLayoutTest::RunTest(const FString& Parameters)
{
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Flow/UI/WBP_SettingsPanel.WBP_SettingsPanel_C"));
	UClass* PregameClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Flow/UI/WBP_Pregame_Deck.WBP_Pregame_Deck_C"));
	if (!TestNotNull(TEXT("settings class"), MenuClass) || !TestNotNull(TEXT("pregame class"), PregameClass))
	{
		return false;
	}
	UUserWidget* Menu = NewObject<UUserWidget>(GetTransientPackage(), MenuClass);
	Menu->Initialize();
	TestNotNull(TEXT("menu retains ranking note"), Menu->GetWidgetFromName(TEXT("Txt_RankingNote")));
	UUserWidget* Pregame = NewObject<UUserWidget>(GetTransientPackage(), PregameClass);
	Pregame->Initialize();
	TestNull(TEXT("pregame omits ranking note"), Pregame->GetWidgetFromName(TEXT("Txt_RankingNote")));
	TestNotNull(TEXT("pregame header badge"), Cast<USKKBRankingBadgeWidget>(Pregame->GetWidgetFromName(TEXT("HeaderRankingBadge"))));
	return true;
}

#endif
