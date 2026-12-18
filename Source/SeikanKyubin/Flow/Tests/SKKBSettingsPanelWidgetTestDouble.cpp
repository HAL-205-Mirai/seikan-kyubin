#include "Flow/Tests/SKKBSettingsPanelWidgetTestDouble.h"

#include "Audio/SKKBAudioSettings.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/Input/FlightInputSettings.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "Input/Events.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingLevelRowWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"

namespace
{
	USKKBSettingRowWidgetTestDouble* MakeOptionRow(UWidgetTree& Tree, const TCHAR* Name, int32 OptionCount)
	{
		TArray<FText> Options;
		for (int32 Index = 0; Index < OptionCount; ++Index)
		{
			Options.Add(FText::FromString(FString::Printf(TEXT("Option %d"), Index)));
		}
		USKKBSettingRowWidgetTestDouble* Row = Tree.ConstructWidget<USKKBSettingRowWidgetTestDouble>(USKKBSettingRowWidgetTestDouble::StaticClass(), Name);
		Row->Assemble(Options);
		return Row;
	}

	USKKBSettingLevelRowWidgetTestDouble* MakeLevelRow(UWidgetTree& Tree, const TCHAR* Name, int32 InMin, int32 InMax, int32 InStep)
	{
		USKKBSettingLevelRowWidgetTestDouble* Row = Tree.ConstructWidget<USKKBSettingLevelRowWidgetTestDouble>(USKKBSettingLevelRowWidgetTestDouble::StaticClass(), Name);
		Row->MinValue = InMin;
		Row->MaxValue = InMax;
		Row->Step = InStep;
		Row->Assemble(10);
		return Row;
	}
}

void USKKBSettingsPanelWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Row_Tabs = MakeOptionRow(*WidgetTree, TEXT("Row_Tabs"), TabCount);
	Row_Fullscreen = MakeOptionRow(*WidgetTree, TEXT("Row_Fullscreen"), 2);
	Row_Quality = MakeOptionRow(*WidgetTree, TEXT("Row_Quality"), 4);
	Row_FrameLimit = MakeOptionRow(*WidgetTree, TEXT("Row_FrameLimit"), 4);
	Row_VSync = MakeOptionRow(*WidgetTree, TEXT("Row_VSync"), 2);
	Row_MotionBlur = MakeOptionRow(*WidgetTree, TEXT("Row_MotionBlur"), 2);
	Row_RoundTime = MakeOptionRow(*WidgetTree, TEXT("Row_RoundTime"), UE_ARRAY_COUNT(USKKBRoundTimeSettings::MinuteOptions));
	Row_InvertY = MakeOptionRow(*WidgetTree, TEXT("Row_InvertY"), 2);
	Row_Sensitivity = MakeLevelRow(*WidgetTree, TEXT("Row_Sensitivity"), 1, 10, 1);
	Row_MasterVolume = MakeLevelRow(*WidgetTree, TEXT("Row_MasterVolume"), 0, 100, 10);
	Row_BgmVolume = MakeLevelRow(*WidgetTree, TEXT("Row_BgmVolume"), 0, 100, 10);
	Row_SfxVolume = MakeLevelRow(*WidgetTree, TEXT("Row_SfxVolume"), 0, 100, 10);

	USKKBButtonWidgetTestDouble* Back = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Back"));
	Back->Assemble();
	Back->RunInitialized();
	Btn_Back = Back;

	Switcher_Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Switcher_Pages"));
	const TArray<TArray<UWidget*>> Pages = {
		{ Row_Fullscreen, Row_Quality, Row_FrameLimit, Row_VSync, Row_MotionBlur },
		{ Row_RoundTime, Row_InvertY, Row_Sensitivity },
		{ Row_MasterVolume, Row_BgmVolume, Row_SfxVolume },
	};
	for (const TArray<UWidget*>& Rows : Pages)
	{
		UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		for (UWidget* Row : Rows)
		{
			Page->AddChild(Row);
		}
		Switcher_Pages->AddChild(Page);
	}
	Column->AddChild(Row_Tabs);
	Column->AddChild(Switcher_Pages);
	Column->AddChild(Btn_Back);

	ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
	InputSettings = NewObject<UFlightInputSettings>(Player);
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GraphicsSettings = NewObject<UFlightGraphicsSettings>(GameInstance);
	AudioSettings = NewObject<USKKBAudioSettings>(GameInstance);
	RoundTimeSettings = NewObject<USKKBRoundTimeSettings>(GameInstance);
}

FReply USKKBSettingsPanelWidgetTestDouble::PressKey(const FKey& Key, bool bRepeat)
{
	return NativeOnKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, bRepeat, 0, 0));
}

FReply USKKBSettingsPanelWidgetTestDouble::ReleaseKey(const FKey& Key)
{
	return NativeOnKeyUp(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
}

USKKBSettingRowWidgetTestDouble* USKKBSettingsPanelWidgetTestDouble::Option(USKKBSettingRowWidget* Row) const
{
	return Cast<USKKBSettingRowWidgetTestDouble>(Row);
}

USKKBSettingLevelRowWidgetTestDouble* USKKBSettingsPanelWidgetTestDouble::Level(USKKBSettingLevelRowWidget* Row) const
{
	return Cast<USKKBSettingLevelRowWidgetTestDouble>(Row);
}
