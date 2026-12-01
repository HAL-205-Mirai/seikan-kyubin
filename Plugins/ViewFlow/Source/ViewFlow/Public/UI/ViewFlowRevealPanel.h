#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ViewFlowInterfaces.h"
#include "ViewFlowRevealPanel.generated.h"

class UWidgetAnimation;

/**
 * A panel the flow reveals: it takes focus only while the flow is interactive in its view and the panel is fully revealed.
 * A Widget Animation named Reveal is played by the progress; without one the subclass draws the reveal itself.
 */
UCLASS()
class VIEWFLOW_API UViewFlowRevealPanel : public UUserWidget, public IViewFlowRevealable
{
	GENERATED_BODY()

public:
	/** The progress from which the panel is interactive, while the flow says it is interactive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="View Flow", meta=(ClampMin="0", ClampMax="1"))
	float InteractiveThreshold = 0.999f;

	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;

	/** The widget named DefaultFocus. */
	virtual UWidget* GetFlowDefaultFocus_Implementation() override;

	float GetFlowReveal() const { return FlowReveal; }
	bool IsFlowInteractive() const { return bFlowInteractive; }

	/** When the panel is interactive, the game is not paused and no widget of the panel has focus: focuses the widget that had focus last, else the default one. Returns true only when the focus was taken, because its caller consumes the key. */
	bool RestoreFocus();

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent) override;

	virtual bool HasFlowFocus() const;
	virtual bool FocusFlowWidget(UWidget* Widget);

	/** The widget of the panel that had focus last. */
	TWeakObjectPtr<UWidget> LastFocusedWidget;

	/** Its time follows the reveal progress: 0 at the start, 1 at the end. */
	UPROPERTY(Transient, meta=(BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> Reveal;

	/** The widget that takes focus when the panel becomes interactive. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> DefaultFocus;

private:
	bool IsFocusOnGameViewport() const;
	void RefreshTiltBoxes() const;
	void ScrubRevealAnimation(float Progress);

	float FlowReveal = 0.f;
	bool bFlowInteractive = false;
	bool bRevealAnimationStarted = false;
};
