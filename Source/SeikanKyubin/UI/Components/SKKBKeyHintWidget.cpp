#include "UI/Components/SKKBKeyHintWidget.h"

#include "Components/TextBlock.h"

void USKKBKeyHintWidget::SetKeyText(FText InKeyText)
{
	KeyText = InKeyText;
	PushProps();
}

void USKKBKeyHintWidget::SetHintText(FText InHintText)
{
	HintText = InHintText;
	PushProps();
}

void USKKBKeyHintWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	PushProps();
}

void USKKBKeyHintWidget::PushProps()
{
	if (Txt_Key)
	{
		Txt_Key->SetText(KeyText);
	}
	if (Txt_Hint)
	{
		Txt_Hint->SetText(HintText);
	}
}
