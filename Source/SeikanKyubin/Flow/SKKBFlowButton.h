#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "UI/Plate/SKKBButtonStyle.h"
#include "SKKBFlowButton.generated.h"

class USKKBPlate;

SEIKANKYUBIN_API ESKKBFlowButtonState ResolveFlowButtonState(bool bLocked, bool bSelected, bool bPressed);

/**
 * A button for the flow panels. Selected means keyboard or gamepad focus. A locked button takes focus like any other
 * but swallows its click, because Slate navigation skips disabled widgets.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBFlowButton : public UButton
{
	GENERATED_BODY()

public:
	USKKBFlowButton();

	/** A locked button can be selected but does not fire On Clicked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button", meta=(DisplayName="Locked"))
	bool bLocked = false;

	/** The look of each state; without one the button shows no colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button")
	TObjectPtr<USKKBButtonStyle> Style;

	/** Shears the content against the slant of the plate style of the current state, so text and icons lean with a slanted plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow Button", meta=(DisplayName="Slant Content"))
	bool bSlantContent = true;

	/** The plate that shows the plate style of each state; without one the button colours its own background. */
	UFUNCTION(BlueprintCallable, Category="Flow Button")
	void SetPlate(USKKBPlate* InPlate);

	/** Applies the look of the current state and returns it; the owning panel calls it every frame with the button's focus. */
	UFUNCTION(BlueprintCallable, Category="Flow Button")
	const FSKKBFlowButtonLook& RefreshLook(bool bSelected);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FReply HandleSlateClicked();

	TWeakObjectPtr<USKKBPlate> Plate;
	TOptional<ESKKBFlowButtonState> ShownState;
};
