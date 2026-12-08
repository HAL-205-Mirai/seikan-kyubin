#pragma once

#include "CoreMinimal.h"
#include "Components/PanelWidget.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "SKKBButtonWidgetTestDouble.generated.h"

class USKKBBox;

/** Counts the On Clicked broadcasts of a button: a dynamic delegate needs a UFUNCTION target. */
UCLASS()
class USKKBButtonWidgetTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnClicked()
	{
		++ClickCount;
	}

	int32 ClickCount = 0;
};

/** A button with a widget tree built in C++: Root holds Hit, the text and image parts and Outer, which holds Inner. */
UCLASS()
class USKKBButtonWidgetTestDouble : public USKKBButtonWidget
{
	GENERATED_BODY()

public:
	using USKKBButtonWidget::Hit;
	using USKKBButtonWidget::Txt_Label;
	using USKKBButtonWidget::Txt_Index;
	using USKKBButtonWidget::Img_Icon;

	UPROPERTY() TObjectPtr<UPanelWidget> Root;
	UPROPERTY() TObjectPtr<USKKBBox> OuterBox;
	UPROPERTY() TObjectPtr<USKKBBox> InnerBox;

	void Assemble();
	void RunInitialized() { NativeOnInitialized(); }
	void RunPreConstruct() { NativePreConstruct(); }
	void RunConstruct() { NativeConstruct(); }
	void EnterFocusPath(EFocusCause Cause = EFocusCause::SetDirectly) { NativeOnAddedToFocusPath(FFocusEvent(Cause, 0)); }
	void LeaveFocusPath() { NativeOnRemovedFromFocusPath(FFocusEvent()); }
};
