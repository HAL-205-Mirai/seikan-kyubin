#include "Flow/Tests/SKKBPregameWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"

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

	Content = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Content"));

	for (UWidget* Part : TArray<UWidget*>{ Btn_Start, Btn_Back, Content })
	{
		Column->AddChild(Part);
	}
}

bool USKKBPregameWidgetTestDouble::StartClickIsBound() const
{
	return Btn_Start->OnClicked.Contains(const_cast<USKKBPregameWidgetTestDouble*>(this), TEXT("HandleStartClicked"));
}

bool USKKBPregameWidgetTestDouble::BackClickIsBound() const
{
	return Btn_Back->OnClicked.Contains(const_cast<USKKBPregameWidgetTestDouble*>(this), TEXT("HandleBackClicked"));
}
