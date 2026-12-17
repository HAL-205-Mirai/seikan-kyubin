#include "UI/Input/Tests/SKKBPadKeyWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/TextBlock.h"

void USKKBPadKeyWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	Img_Frame = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Frame"));
	Txt_Key = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Key"));
	Root->AddChild(Img_Frame);
	Root->AddChild(Txt_Key);
}
