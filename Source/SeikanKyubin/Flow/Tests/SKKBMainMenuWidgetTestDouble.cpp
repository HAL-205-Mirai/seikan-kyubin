#include "Flow/Tests/SKKBMainMenuWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Flow/Tests/SKKBCreditPanelWidgetTestDouble.h"
#include "Flow/Tests/SKKBSettingsPanelWidgetTestDouble.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"
#include "ViewFlowTiltBox.h"

namespace
{
	USKKBButtonWidgetTestDouble* MakeTile(UWidgetTree& Tree, const TCHAR* Name)
	{
		USKKBButtonWidgetTestDouble* Tile = Tree.ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), Name);
		Tile->Assemble();
		Tile->RunInitialized();
		return Tile;
	}
}

void USKKBMainMenuWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	USKKBHeroButtonWidgetTestDouble* Hero = WidgetTree->ConstructWidget<USKKBHeroButtonWidgetTestDouble>(USKKBHeroButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Start"));
	Hero->Assemble();
	Hero->RunInitialized();
	Btn_Start = Hero;

	Btn_Setting = MakeTile(*WidgetTree, TEXT("Btn_Setting"));
	Btn_Credit = MakeTile(*WidgetTree, TEXT("Btn_Credit"));
	Btn_Exit = MakeTile(*WidgetTree, TEXT("Btn_Exit"));
	Box_Title = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Box_Title"));
	Switcher_Title = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Switcher_Title"));
	Switcher_Title->AddChild(WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()));
	Switcher_Title->AddChild(WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()));
	USKKBSettingsPanelWidgetTestDouble* Panel = WidgetTree->ConstructWidget<USKKBSettingsPanelWidgetTestDouble>(USKKBSettingsPanelWidgetTestDouble::StaticClass(), TEXT("Panel_Settings"));
	Panel->Assemble();
	Panel_Settings = Panel;
	Switcher_Deck = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Switcher_Deck"));
	Switcher_Deck->AddChild(WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()));
	Switcher_Deck->AddChild(Panel_Settings);
	USKKBCreditPanelWidgetTestDouble* CreditPanel = WidgetTree->ConstructWidget<USKKBCreditPanelWidgetTestDouble>(USKKBCreditPanelWidgetTestDouble::StaticClass(), TEXT("Panel_Credit"));
	CreditPanel->Assemble();
	Panel_Credit = CreditPanel;
	Switcher_Deck->AddChild(Panel_Credit);
	TiltBox = WidgetTree->ConstructWidget<UViewFlowTiltBox>(UViewFlowTiltBox::StaticClass(), TEXT("TiltBox"));
	TiltContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TiltContent"));
	Txt_Version = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Version"));

	for (UWidget* Part : TArray<UWidget*>{ Btn_Start, Btn_Setting, Btn_Credit, Btn_Exit, Box_Title, Switcher_Title, Switcher_Deck, TiltBox, TiltContent, Txt_Version })
	{
		Column->AddChild(Part);
	}
}

bool USKKBMainMenuWidgetTestDouble::StartClickIsBound() const
{
	return Btn_Start->OnClicked.Contains(const_cast<USKKBMainMenuWidgetTestDouble*>(this), TEXT("HandleStartClicked"));
}

USKKBSettingsPanelWidgetTestDouble* USKKBMainMenuWidgetTestDouble::GetPanel() const
{
	return Cast<USKKBSettingsPanelWidgetTestDouble>(Panel_Settings);
}

USKKBCreditPanelWidgetTestDouble* USKKBMainMenuWidgetTestDouble::GetCreditPanel() const
{
	return Cast<USKKBCreditPanelWidgetTestDouble>(Panel_Credit);
}
