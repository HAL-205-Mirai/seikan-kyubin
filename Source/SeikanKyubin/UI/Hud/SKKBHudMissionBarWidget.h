#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudMissionFrame.h"
#include "UI/Hud/SKKBHudMissionMotion.h"
#include "SKKBHudMissionBarWidget.generated.h"

class UCanvasPanel;
class UImage;
class USizeBox;
class UTextBlock;

/**
 * The MISSION bar: the cargo rule's condition on the left half, the special objective's rank on the right half, the docked
 * condition text and the objective's hint under the bar. The HUD calls ApplyFrame every tick; nothing draws without a special order.
 * In the designer the widget keeps the WBP's sample.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudMissionBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The most ranks the bar's label and tick slots take. */
	static constexpr int32 MaxRanks = 3;

	void ApplyFrame(const FSKKBHudMissionFrame& Frame, float DeltaSeconds);

	/** Flashes the docked condition text and the objective's hint in the flash colour; a hidden bar drops it. */
	void FlashHints() { FlashHints(HintFlashCount); }

	/** The same flash, Count times instead of HintFlashCount. */
	void FlashHints(int32 Count)
	{
		HintFlashElapsedS = 0.f;
		ActiveHintFlashCount = Count;
	}

	/** The HUD's reveal, multiplied into the bar's own fade. */
	float HudReveal = 1.f;

	/** How many ranks the bar shows; rank i of N sits at (i + 1) / N of the way to the objective's target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank", meta = (ClampMin = "1", ClampMax = "3"))
	int32 RankCount = 1;

	/** The whole rank ladder, low to high; the shown ranks take its last entries, so the outermost label is always the last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank")
	TArray<FText> RankLabels = { FText::FromString(TEXT("S")), FText::FromString(TEXT("SS")), FText::FromString(TEXT("SSS")) };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank")
	FSKKBHudMissionHintFormats HintFormats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank")
	FSKKBHudMissionObjectiveIcons ObjectiveIcons;

	/** The objective's hint shows at least this long after the bar appears before Cleared replaces it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank", meta = (ClampMin = "0.0", Units = "s"))
	float MinObjectiveHintSeconds = 2.f;

	/** A rank label's right edge sits this far left of its tick (the prototype's 8 plus the glyph's side bearing and lean). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Rank", meta = (ClampMin = "0.0"))
	float RankLabelInsetFromTick = 13.32f;

	/** The cargo colour's opacity on the condition fill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ConditionFillOpacity = 0.55f;

	/** Under this share of a time limit left the bar warns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TimeLimitWarningFraction = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour")
	FLinearColor WarnColour = FLinearColor::FromSRGBColor(FColor(0xF2, 0x71, 0x1C));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour")
	FLinearColor PlateColour = FLinearColor::FromSRGBColor(FColor(0xEE, 0xF3, 0xF7));

	/** The cargo icon of a failed condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour")
	FLinearColor DimColour = FLinearColor::FromSRGBColor(FColor(0x3F, 0x55, 0x8F));

	/** The label of the highest rank reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Colour")
	FLinearColor RankReachedColour = FLinearColor::FromSRGBColor(FColor(0xF0, 0x56, 0x9F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Motion")
	FSKKBHudMissionFade Fade;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Hint Flash")
	FLinearColor HintFlashColour = FLinearColor::FromSRGBColor(FColor(0xE5, 0x39, 0x35));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Hint Flash", meta = (ClampMin = "0"))
	int32 HintFlashCount = 3;

	/** One flash: the flash colour for the first half, the text's own colour for the second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Hint Flash", meta = (ClampMin = "0.0", Units = "s"))
	float HintFlashPeriodS = 0.4f;

protected:
	virtual void NativeConstruct() override;

	/** Sizes the condition fill to the condition's share of the left half; it hangs on the half's right edge, the bar's middle. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_ConditionFill;

	/** The plate under the fill: it hides the hatch behind a translucent fill. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_ConditionPlate;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_ConditionFill;

	/** Sizes the rank fill to the objective's share of the right half; it starts at the bar's middle. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_RankFill;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_Tick1;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_Tick2;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Rank1;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Rank2;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Rank3;

	/** The cargo marker's group: the disc, the cargo icon, the warning sign and the failed strike. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> Marker_Cargo;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_CargoIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_WarnSign;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_FailedStrike;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_RankMarker;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_RowIconLeft;

	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UImage> Img_RowIconRight;

	/** The docked condition text, the row's left side. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Dock;

	/** The objective's hint, the row's right side; its right edge stays put. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission", meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Hint;

private:
	void ApplyCondition(const FSKKBHudMissionFrame& Frame, const SKKBHudMission::FMarkerCentres& Markers);
	void ApplyRank(const FSKKBHudMissionFrame& Frame, const SKKBHudMission::FMarkerCentres& Markers);
	void SetCargoIcon(UTexture2D* Icon);
	void ApplyHintFlash(float DeltaSeconds);

	FSKKBHudMissionFrame Shown;
	float HintShownSeconds = 0.f;
	TOptional<float> HintFlashElapsedS;
	int32 ActiveHintFlashCount = 0;
	bool bHintFlashOn = false;
	/** The WBP's text colours, restored between and after the flashes. */
	FSlateColor DefaultDockColour;
	FSlateColor DefaultHintColour;
	bool bRuntimeReady = false;
	TWeakObjectPtr<UTexture2D> ShownIcon;
	/** The WBP's row icon brushes: an empty icon in the data shows them. */
	FSlateBrush DefaultRowIconLeft;
	FSlateBrush DefaultRowIconRight;
};
