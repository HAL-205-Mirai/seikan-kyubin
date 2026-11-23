#pragma once

#include "CoreMinimal.h"
#include "ViewFlowRevealPanel.h"
#include "SKKBFlowMockPanel.generated.h"

class UButton;
class UViewFlowTiltBox;

/** A wireframe flow panel: one button that goes to a view. */
UCLASS()
class SEIKANKYUBIN_API USKKBFlowMockPanel : public UViewFlowRevealPanel
{
	GENERATED_BODY()

public:
	/** The view the action button goes to. */
	UPROPERTY(EditDefaultsOnly, Category="Mock Panel")
	FName ActionView;

	virtual void SetFlowReveal(float Progress, bool bInteractive) override;

protected:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> ActionButton;

	/** The 3D tilt box around the panel content; the result card has none. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UViewFlowTiltBox> TiltBox;

	/** The header plate, which floats above the panel inside the tilt box. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> HeaderPlate;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual UWidget* GetFlowDefaultFocus() const override;

private:
	UFUNCTION()
	void HandleActionClicked();
};
