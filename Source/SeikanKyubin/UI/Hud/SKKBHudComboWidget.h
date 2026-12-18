#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudComboFrame.h"
#include "UI/Hud/SKKBHudComboState.h"
#include "SKKBHudComboWidget.generated.h"

class UHorizontalBox;
class UImage;
class USizeBox;
class USKKBBox;
class UTextBlock;

/**
 * The COMBO row: pool x mult, the timer bar, up to three event rows and the settle ghost. The HUD calls ApplyFrame
 * every tick; motion and rules are FHudComboState's. In the designer the widget keeps the WBP's sample values.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudComboWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USKKBHudComboWidget(const FObjectInitializer& ObjectInitializer);

	void ApplyFrame(const FSKKBHudComboFrame& Frame, float DeltaSeconds);

	/** Count-ups, punch, blink, event rows and ghost; the defaults are the prototype's values, except the shake amplitude (design units, drawn at 2x). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo")
	FHudComboTuning Tuning;

	/** Width of the track the timer fill covers at a full window, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Timer", meta=(ClampMin="0"))
	float TimerFillWidthAtFull = 186.f;

	/** Seconds the pink fill takes to grow from empty to a full bar after a refresh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Timer", meta=(ClampMin="0"))
	float TrueRiseSeconds = 0.1f;

	/** Seconds the yellow fill takes to grow from empty to a full bar once pink has arrived. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Timer", meta=(ClampMin="0"))
	float DelayedRiseSeconds = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Colour")
	FLinearColor MultAtCapColor = FLinearColor::FromSRGBColor(FColor(0xF0, 0x56, 0x9F));

	/** The palette colour of a warning, a failure or a penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName AlertToken = TEXT("Warn");

	/** Where the settle ghost lands, in absolute Slate units; without one the ghost only shakes. */
	void SetGhostTarget(const FVector2D& TargetAbsolute);

	/** A settle ghost is up and has not reached SCORE yet. */
	bool IsGhostFlying() const { return Combo.bGhost && Combo.GhostFly() < 1.f; }

	/** True on the ApplyFrame in which the settle ghost reaches SCORE. */
	bool HasSettleGhostJustLanded() const { return Combo.HasSettleGhostJustLanded(); }

protected:
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<USKKBBox> TimerFrame;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UImage> Img_Track;

	/** Clips the pink image to the true value's share of the track. */
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<USizeBox> Clip_True;

	/** Clips the yellow image to the delayed value's share of the track; it draws over the pink one. */
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<USizeBox> Clip_Fill;

	/** Holds Txt_Pool and Txt_Mult; its box centres the row. */
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UHorizontalBox> Row;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Pool;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Mult;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Event0;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Event1;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Event2;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Ghost;

	virtual void NativeConstruct() override;

private:
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	void PrepareRuntimeLayout();
	void ApplyRow(const FSKKBHudComboFrame& Frame, bool bShown, float DeltaSeconds);
	void ApplyTimer(const FSKKBHudComboFrame& Frame, float DeltaSeconds);
	void HideTimer();
	void ApplyEvents();
	void ApplyGhost();
	FVector2D MeasureText(const UTextBlock& Text, const FString& String) const;

	FHudComboState Combo;
	FSKKBHudComboTimerBar TimerBar;
	TOptional<FVector2D> GhostTargetAbsolute;
	TArray<TObjectPtr<UTextBlock>> EventRows;

	FLinearColor RowColor = FLinearColor::White;
	bool bRuntimeLayoutReady = false;
};
