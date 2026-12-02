#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ViewFlowInterfaces.generated.h"

class UWidget;

UINTERFACE(MinimalAPI, Blueprintable)
class UViewFlowControllable : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by the subject pawn: the flow takes it over in a view with Subject Pose Controlled and gives it back after. */
class VIEWFLOW_API IViewFlowControllable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowControlled(bool bControlled);

	/**
	 * Each frame while the flow controls the subject: the share of the speed it had when the flow took it over.
	 * 1 - the eased progress during the transition that took it over, 0 at every other time.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowSpeedScale(float Scale);
};

UINTERFACE(MinimalAPI, Blueprintable)
class UViewFlowRevealable : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by a widget the flow drives: a panel of a view, or an existing widget such as the HUD. */
class VIEWFLOW_API IViewFlowRevealable
{
	GENERATED_BODY()

public:
	/** Each frame: how far the widget shows (0..1), and whether the flow lets it take input: in its view, or on the end view of a transition that keeps the cover. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowReveal(float Progress, bool bInteractive);

	/** Each frame of a transition with a Fill cue for this widget, and 0 when the transition completes. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowFill(FName Target, float Progress);

	/** The widget that takes focus when the flow becomes interactive in this widget's view; none takes no focus. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	UWidget* GetFlowDefaultFocus();

	/** The iris starts or ends over this widget; does nothing by default. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowIrisActive(bool bActive);
};
