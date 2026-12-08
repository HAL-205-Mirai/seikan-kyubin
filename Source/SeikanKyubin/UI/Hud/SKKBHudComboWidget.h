#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/HudState.h"
#include "UI/Hud/SKKBHudComboFrame.h"
#include "SKKBHudComboWidget.generated.h"

class UCanvasPanelSlot;
class UImage;
class USizeBox;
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Colour")
	FLinearColor MultAtCapColor = FLinearColor::FromSRGBColor(FColor(0xF0, 0x56, 0x9F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Colour")
	FLinearColor GhostInterruptColor = FLinearColor::FromSRGBColor(FColor(0xF2, 0x71, 0x1C));

	/** Where the ghost lands: its ink's left edge and mid height in this widget's canvas. The SCORE value sits at stage (32, 72), this widget's canvas starts at (864, 824). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo|Ghost")
	FVector2D GhostLanding = FVector2D(-832.0, -752.0);

protected:
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UImage> Img_Frame;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UImage> Img_Track;

	/** Clips the fill image to the timer's share of the track. */
	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<USizeBox> Clip_Fill;

	UPROPERTY(BlueprintReadOnly, Category="Combo", meta=(BindWidget))
	TObjectPtr<UImage> Img_Head;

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
	void PrepareRuntimeLayout();
	void ApplyRow(const FSKKBHudComboFrame& Frame, bool bShown);
	void ApplyTimer(const FSKKBHudComboFrame& Frame);
	void ApplyEvents();
	void ApplyGhost();
	FVector2D MeasureText(const UTextBlock& Text, const FString& String) const;
	static UCanvasPanelSlot* CanvasSlotOf(const UWidget& Widget);

	FHudComboState Combo;
	TArray<TObjectPtr<UTextBlock>> EventRows;

	FLinearColor RowColor = FLinearColor::White;
	float RowCenterX = 0.f;
	float PoolTop = 0.f;
	float EventTop0 = 0.f;
	float TimerFillLeft = 0.f;
	float HeadWidth = 0.f;
	bool bRuntimeLayoutReady = false;
};
