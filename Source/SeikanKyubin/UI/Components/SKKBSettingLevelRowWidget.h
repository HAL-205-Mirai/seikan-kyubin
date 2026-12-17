#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBSettingLevelRowWidget.generated.h"

class UButton;
class UHorizontalBox;
class UTextBlock;
class USKKBSettingOptionWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBSettingLevelValueChanged, int32, NewValue);

/**
 * One setting with a value on a scale (a volume, a sensitivity) and one focus stop: Left and Right and a click on a segment change the
 * value by steps, and a plate shows it. The segments are placed children of Box_Segments, each an SKKB Box or a widget that holds one.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBSettingLevelRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level")
	FText Caption;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level")
	int32 MinValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level")
	int32 MaxValue = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level", meta=(ClampMin="1"))
	int32 Step = 10;

	/** Appended to the value on the plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level")
	FText Suffix;

	/** The size of one segment as the widget blueprint lays it out; a click is matched to a segment with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level")
	FVector2D SegmentSize = FVector2D(12.0, 16.0);

	/** The gap between two segments as the widget blueprint lays it out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Level", meta=(ClampMin="0"))
	float SegmentGap = 4.f;

	/** Set by the owner through SetValue. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Setting Level")
	int32 Value = 0;

	/** Fires once per change by the player, never from SetValue. */
	UPROPERTY(BlueprintAssignable, Category="Setting Level")
	FSKKBSettingLevelValueChanged OnValueChanged;

	/** Clamps the value and shows it; does not broadcast. */
	UFUNCTION(BlueprintCallable, Category="Setting Level")
	void SetValue(int32 NewValue);

	/** The focus target, for a view that sets a navigation rule or a default focus. */
	UFUNCTION(BlueprintPure, Category="Setting Level")
	UButton* GetHit() const { return Hit; }

	/** Segment Index is filled while Index x Step is below the value. */
	static bool IsSegmentFilled(int32 Index, int32 InValue, int32 InStep);

	/** The segment under LocalX, counted from the left edge of the first segment; a gap belongs to the segment before it; -1 outside. */
	static int32 SegmentIndexAt(float LocalX, float SegmentWidth, float Gap, int32 SegmentCount);

	/** A click on segment Index sets that segment's level; the first segment at exactly one step goes to MinValue when that is 0. */
	static int32 ValueForSegmentClick(int32 Index, int32 CurrentValue, int32 InMinValue, int32 InMaxValue, int32 InStep);

protected:
	UPROPERTY(BlueprintReadOnly, Category="Setting Level", meta=(BindWidget))
	TObjectPtr<UButton> Hit;

	UPROPERTY(BlueprintReadOnly, Category="Setting Level", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Caption;

	UPROPERTY(BlueprintReadOnly, Category="Setting Level", meta=(BindWidget))
	TObjectPtr<UHorizontalBox> Box_Segments;

	UPROPERTY(BlueprintReadOnly, Category="Setting Level", meta=(BindWidget))
	TObjectPtr<USKKBSettingOptionWidget> Plate;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	UFUNCTION() UWidget* HandleNavigateLeft(EUINavigation Direction);
	UFUNCTION() UWidget* HandleNavigateRight(EUINavigation Direction);
	UFUNCTION() void HandleHitHovered();
	UFUNCTION() void HandleHitUnhovered();

	void StepByPlayer(int32 Direction);
	void ChangeByPlayer(int32 NewValue);
	void ShowValue();
	void ShowOutline();

	bool bFocused = false;
	bool bHovered = false;
};
