#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ViewFlowRevealPanel.generated.h"

/** A panel the director fades with the flow: it shows in its view, takes focus only while the flow is settled in that view. */
UCLASS()
class VIEWFLOW_API UViewFlowRevealPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called by the director each frame: the fade progress 0..1, and whether the flow is settled in this panel's view. */
	virtual void SetFlowReveal(float Progress, bool bInteractive);

	float GetFlowReveal() const { return FlowReveal; }
	bool IsFlowInteractive() const { return bFlowInteractive; }

protected:
	/** The widget that takes focus when the panel becomes interactive; none takes no focus. */
	virtual UWidget* GetFlowDefaultFocus() const { return nullptr; }

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	bool HasFlowFocus() const;
	void FocusDefaultWidget() const;

	float FlowReveal = 0.f;
	bool bFlowInteractive = false;
};
