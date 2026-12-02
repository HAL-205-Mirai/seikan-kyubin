#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void USKKBResultCardWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Txt_DateValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_DateValue"));
	Txt_TimeValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_TimeValue"));
	Txt_SlipValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_SlipValue"));
	Txt_ScoreValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ScoreValue"));
	Img_Barcode = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Barcode"));
	Img_Qr = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Qr"));
	Img_TearLine = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_TearLine"));
	for (UWidget* Part : TArray<UWidget*>{ Txt_DateValue, Txt_TimeValue, Txt_SlipValue, Txt_ScoreValue, Img_Barcode, Img_Qr, Img_TearLine })
	{
		Column->AddChild(Part);
	}
}
