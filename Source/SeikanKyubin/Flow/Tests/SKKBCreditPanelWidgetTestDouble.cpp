#include "Flow/Tests/SKKBCreditPanelWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Input/Events.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"

void USKKBCreditPanelWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Scroll_Body = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll_Body"));
	USKKBButtonWidgetTestDouble* Back = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Back"));
	Back->Assemble();
	Back->RunInitialized();
	Btn_Back = Back;

	Column->AddChild(Scroll_Body);
	Column->AddChild(Btn_Back);
}

FReply USKKBCreditPanelWidgetTestDouble::PressKey(const FKey& Key, bool bRepeat)
{
	return NativeOnKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, bRepeat, 0, 0));
}

FReply USKKBCreditPanelWidgetTestDouble::ReleaseKey(const FKey& Key)
{
	return NativeOnKeyUp(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
}
