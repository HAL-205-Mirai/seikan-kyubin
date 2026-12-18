#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/Box/SKKBBox.h"

bool USKKBSettingOptionWidgetTestDouble::Initialize()
{
	Assemble();
	const bool bFirstInitialize = Super::Initialize();
	NativeOnInitialized();
	return bFirstInitialize;
}

void USKKBSettingOptionWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Txt_Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Label"));
	Btn_Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Hit"));
	Plate = WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), TEXT("Plate"));
	Body = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Body"));
	Outline = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Outline"));
	Flash = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Flash"));
	for (UWidget* Part : TArray<UWidget*>{ Txt_Label, Btn_Hit, Plate, Body, Outline, Flash })
	{
		Column->AddChild(Part);
	}
}
