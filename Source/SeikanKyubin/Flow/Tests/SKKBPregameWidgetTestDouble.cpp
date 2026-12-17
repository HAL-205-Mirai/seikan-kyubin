#include "Flow/Tests/SKKBPregameWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightInputSettings.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"

void USKKBPregameWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	USKKBHeroButtonWidgetTestDouble* Hero = WidgetTree->ConstructWidget<USKKBHeroButtonWidgetTestDouble>(USKKBHeroButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Start"));
	Hero->Assemble();
	Hero->RunInitialized();
	Btn_Start = Hero;

	USKKBButtonWidgetTestDouble* Back = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Back"));
	Back->Assemble();
	Back->RunInitialized();
	Btn_Back = Back;

	USKKBSettingRowWidgetTestDouble* Row = WidgetTree->ConstructWidget<USKKBSettingRowWidgetTestDouble>(USKKBSettingRowWidgetTestDouble::StaticClass(), TEXT("Row_InvertY"));
	Row->Assemble({ FText::FromString(TEXT("Inverted")), FText::FromString(TEXT("Normal")) });
	Row_InvertY = Row;

	LeftContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LeftContent"));
	RightContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RightContent"));
	Buttons = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Buttons"));

	for (UWidget* Part : TArray<UWidget*>{ Btn_Start, Btn_Back, Row_InvertY, LeftContent, RightContent, Buttons })
	{
		Column->AddChild(Part);
	}

	ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
	Settings = NewObject<UFlightInputSettings>(Player);
}

bool USKKBPregameWidgetTestDouble::StartClickIsBound() const
{
	return Btn_Start->OnClicked.Contains(const_cast<USKKBPregameWidgetTestDouble*>(this), TEXT("HandleStartClicked"));
}

bool USKKBPregameWidgetTestDouble::BackClickIsBound() const
{
	return Btn_Back->OnClicked.Contains(const_cast<USKKBPregameWidgetTestDouble*>(this), TEXT("HandleBackClicked"));
}

USKKBSettingRowWidgetTestDouble* USKKBPregameWidgetTestDouble::GetRow() const
{
	return Cast<USKKBSettingRowWidgetTestDouble>(Row_InvertY);
}
