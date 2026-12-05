#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/Box/SKKBBox.h"

void USKKBButtonWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;
	Root = Column;

	Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Hit"));
	Txt_Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Label"));
	Txt_Index = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Index"));
	Img_Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Icon"));
	OuterBox = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Outer"));
	InnerBox = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Inner"));

	OuterBox->AddChild(InnerBox);
	for (UWidget* Part : TArray<UWidget*>{ Hit, Txt_Label, Txt_Index, Img_Icon, OuterBox })
	{
		Column->AddChild(Part);
	}
}
