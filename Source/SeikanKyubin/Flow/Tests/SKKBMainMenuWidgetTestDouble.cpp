#include "Flow/Tests/SKKBMainMenuWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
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

	Btn_Tutorial = MakeTile(*WidgetTree, TEXT("Btn_Tutorial"));
	Btn_Data = MakeTile(*WidgetTree, TEXT("Btn_Data"));
	Btn_Setting = MakeTile(*WidgetTree, TEXT("Btn_Setting"));
	Btn_Exit = MakeTile(*WidgetTree, TEXT("Btn_Exit"));
	Box_Title = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Box_Title"));
	TiltBox = WidgetTree->ConstructWidget<UViewFlowTiltBox>(UViewFlowTiltBox::StaticClass(), TEXT("TiltBox"));
	TiltContent = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TiltContent"));

	for (UWidget* Part : TArray<UWidget*>{ Btn_Start, Btn_Tutorial, Btn_Data, Btn_Setting, Btn_Exit, Box_Title, TiltBox, TiltContent })
	{
		Column->AddChild(Part);
	}
}

bool USKKBMainMenuWidgetTestDouble::StartClickIsBound() const
{
	return Btn_Start->OnClicked.Contains(const_cast<USKKBMainMenuWidgetTestDouble*>(this), TEXT("HandleStartClicked"));
}
