#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"

void USKKBSettingRowWidgetTestDouble::Assemble(const TArray<FText>& InOptions)
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Hit"));
	Txt_Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Caption"));
	Box_Options = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Box_Options"));
	for (UWidget* Part : TArray<UWidget*>{ Hit, Txt_Caption, Box_Options })
	{
		Column->AddChild(Part);
	}

	Options = InOptions;
	OptionClass = USKKBSettingOptionWidgetTestDouble::StaticClass();
	NativeOnInitialized();
	NativePreConstruct();
}

USKKBSettingOptionWidgetTestDouble* USKKBSettingRowWidgetTestDouble::GetOption(int32 Index) const
{
	return Cast<USKKBSettingOptionWidgetTestDouble>(Box_Options->GetChildAt(Index));
}
