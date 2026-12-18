#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBCreditPanelWidget.h"
#include "SKKBCreditPanelWidgetTestDouble.generated.h"

/** A credit panel with a widget tree built in C++: one scroll box and Back. */
UCLASS()
class USKKBCreditPanelWidgetTestDouble : public USKKBCreditPanelWidget
{
	GENERATED_BODY()

public:
	using USKKBCreditPanelWidget::Btn_Back;
	using USKKBCreditPanelWidget::Scroll_Body;
	using USKKBCreditPanelWidget::OnOpened;
	using USKKBCreditPanelWidget::ScrollFromPad;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	FReply PressKey(const FKey& Key, bool bRepeat = false);
	FReply ReleaseKey(const FKey& Key);
};
