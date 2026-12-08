#pragma once

#include "CoreMinimal.h"
#include "UI/ViewFlowRevealPanel.h"
#include "SKKBFlowViewWidget.generated.h"

/**
 * The shared base of the flow views: the panel stays opaque and the reveal is drawn as an eased render opacity on the contents.
 * A subclass that needs the previous progress reads GetFlowReveal() before it calls Super.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBFlowViewWidget : public UViewFlowRevealPanel
{
	GENERATED_BODY()

public:
	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;

protected:
	/** The widgets that fade with the reveal. Null entries are skipped. */
	virtual TArray<UWidget*> GetRevealContents() const { return {}; }

	/** Asks the director to go to the view and plays the View Transition sound when it accepts; false when it has no director or a transition is running. */
	bool GoToFlowView(FName View);

private:
	float EaseRevealOpacity(float Progress, float PreviousProgress);

	bool bRevealFalling = false;
	float RevealTurnProgress = 0.f;
	float RevealTurnOpacity = 0.f;
	float RevealOpacity = 0.f;
};
