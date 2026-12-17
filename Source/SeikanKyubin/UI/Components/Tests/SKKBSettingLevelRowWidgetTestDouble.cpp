#include "UI/Components/Tests/SKKBSettingLevelRowWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"

void USKKBSettingLevelRowWidgetTestDouble::Assemble(int32 SegmentCount)
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Hit"));
	Txt_Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Caption"));
	Box_Segments = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Box_Segments"));
	Plate = WidgetTree->ConstructWidget<USKKBSettingOptionWidgetTestDouble>(USKKBSettingOptionWidgetTestDouble::StaticClass(), TEXT("Plate"));
	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		Box_Segments->AddChild(WidgetTree->ConstructWidget<USKKBBox>(USKKBBox::StaticClass(), *FString::Printf(TEXT("Segment_%d"), Index)));
	}
	for (UWidget* Part : TArray<UWidget*>{ Hit, Txt_Caption, Box_Segments, Plate })
	{
		Column->AddChild(Part);
	}

	NativeOnInitialized();
	NativePreConstruct();
}

USKKBBox* USKKBSettingLevelRowWidgetTestDouble::GetSegment(int32 Index) const
{
	return Cast<USKKBBox>(Box_Segments->GetChildAt(Index));
}

USKKBSettingOptionWidgetTestDouble* USKKBSettingLevelRowWidgetTestDouble::GetPlate() const
{
	return Cast<USKKBSettingOptionWidgetTestDouble>(Plate);
}
