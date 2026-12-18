#pragma once

#include "CoreMinimal.h"
#include "UI/Components/SKKBSettingRowWidget.h"
#include "SKKBSettingRowWidgetTestDouble.generated.h"

class USKKBSettingOptionWidgetTestDouble;

/** Counts and records the On Value Changed broadcasts of a row: a dynamic delegate needs a UFUNCTION target. */
UCLASS()
class USKKBSettingRowWidgetTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnValueChanged(int32 NewIndex)
	{
		Changes.Add(NewIndex);
	}

	TArray<int32> Changes;
};

/** A setting row with a widget tree built in C++: the hit button, the caption and the box that holds the options. */
UCLASS()
class USKKBSettingRowWidgetTestDouble : public USKKBSettingRowWidget
{
	GENERATED_BODY()

public:
	using USKKBSettingRowWidget::Hit;
	using USKKBSettingRowWidget::Txt_Caption;
	using USKKBSettingRowWidget::Box_Options;

	/** Builds the tree, sets the options and runs initialize and pre-construct, as the engine does. */
	void Assemble(const TArray<FText>& InOptions);
	void RunPreConstruct() { NativePreConstruct(); }
	void RunConstruct() { NativeConstruct(); }
	void EnterFocusPath(EFocusCause Cause = EFocusCause::SetDirectly) { NativeOnAddedToFocusPath(FFocusEvent(Cause, 0)); }
	void LeaveFocusPath() { NativeOnRemovedFromFocusPath(FFocusEvent()); }

	USKKBSettingOptionWidgetTestDouble* GetOption(int32 Index) const;
};
