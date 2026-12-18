#pragma once

#include "CoreMinimal.h"
#include "UI/Components/SKKBSettingLevelRowWidget.h"
#include "SKKBSettingLevelRowWidgetTestDouble.generated.h"

class USKKBBox;
class USKKBSettingOptionWidgetTestDouble;

/** Records the On Value Changed broadcasts of a level row: a dynamic delegate needs a UFUNCTION target. */
UCLASS()
class USKKBSettingLevelRowWidgetTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnValueChanged(int32 NewValue)
	{
		Changes.Add(NewValue);
	}

	TArray<int32> Changes;
};

/** A level row with a widget tree built in C++: the hit button, the caption, the plate and a box of SKKB Box segments. */
UCLASS()
class USKKBSettingLevelRowWidgetTestDouble : public USKKBSettingLevelRowWidget
{
	GENERATED_BODY()

public:
	using USKKBSettingLevelRowWidget::Hit;
	using USKKBSettingLevelRowWidget::Txt_Caption;
	using USKKBSettingLevelRowWidget::Box_Segments;
	using USKKBSettingLevelRowWidget::Plate;

	/** Builds the tree with SegmentCount segments and runs initialize and pre-construct, as the engine does. */
	void Assemble(int32 SegmentCount);
	void EnterFocusPath(EFocusCause Cause = EFocusCause::SetDirectly) { NativeOnAddedToFocusPath(FFocusEvent(Cause, 0)); }
	void LeaveFocusPath() { NativeOnRemovedFromFocusPath(FFocusEvent()); }

	USKKBBox* GetSegment(int32 Index) const;
	USKKBSettingOptionWidgetTestDouble* GetPlate() const;
};
