#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudScaleColumnWidget.generated.h"

/** Which side of the screen the column stands on; its scale and box face outward. */
UENUM(BlueprintType)
enum class EHudColumnSide : uint8
{
	Left,
	Right,
};

/** The frame value a column reads, and with it the box's number format. */
UENUM(BlueprintType)
enum class EHudColumnReadout : uint8
{
	/** Speed, one decimal. */
	Speed,
	/** Distance, three integer digits. */
	Radius,
};

/** One instrument column: frame upright, tick scale, caption, pointed value box and optional energy bar. */
UCLASS()
class FLIGHTHUD_API UHudScaleColumnWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudScaleColumnWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD")
	EHudColumnSide Side = EHudColumnSide::Left;

	UPROPERTY(EditAnywhere, Category = "HUD")
	EHudColumnReadout Readout = EHudColumnReadout::Speed;

	UPROPERTY(EditAnywhere, Category = "HUD|Caption")
	FText Caption;

	/** From the frame upright outward to the caption's near edge, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Caption")
	float CaptionX = 13.f;

	/** The caption's vertical centre, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Caption")
	float CaptionY = 173.4f;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale")
	int32 Min = 0;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale")
	int32 Max = 120;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 1))
	int32 MinorStep = 10;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 1))
	int32 MajorStep = 50;

	/** Labels Max even when it is not on a major or minor step. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale")
	bool bLabelMax = true;

	/** From the inner edge of the frame's top line down to the Max tick, in local pixels; the slot's stretch does not scale it. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float TickTopGap = 60.f;

	/** From the Min tick down to the inner edge of the frame's bottom line, in local pixels. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float TickBottomGap = 53.f;

	/** Distance from the frame upright to the near end of every tick, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float TickGap = 8.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float MinorTickLength = 9.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float MajorTickLength = 18.5f;

	/** From the far end of the major ticks to the readout box's tip, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float ReadoutGap = 40.5f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bShowEnergyBar = true;

	/** From the inner edge of the frame upright to the bar, in local pixels; the slot's stretch does not scale it. */
	UPROPERTY(EditAnywhere, Category = "HUD|Energy Bar", meta = (ClampMin = 0, EditCondition = "bShowEnergyBar"))
	float EnergyBarGapX = 5.4f;

	/** From the inner edges of the frame's top and bottom lines to the bar's ends, in local pixels. */
	UPROPERTY(EditAnywhere, Category = "HUD|Energy Bar", meta = (ClampMin = 0, EditCondition = "bShowEnergyBar"))
	float EnergyBarGapY = 11.4f;

	/** Local pixels; the slot's stretch does not scale it. */
	UPROPERTY(EditAnywhere, Category = "HUD|Energy Bar", meta = (ClampMin = 0, EditCondition = "bShowEnergyBar"))
	float EnergyBarWidth = 4.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TickLabelFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo CaptionFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo ReadoutFont;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float FrameThickness = 1.2f;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float MinorTickThickness = 1.1f;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float MajorTickThickness = 1.1f;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float BoxThickness = 1.5f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor FrameColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TickColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TickLabelColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CaptionColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor BoxFillColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor BoxLineColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor ReadoutColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color", meta = (EditCondition = "bShowEnergyBar"))
	FLinearColor BarTrackColor;

	/** The true energy, drawn behind the lagged fill. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color", meta = (EditCondition = "bShowEnergyBar"))
	FLinearColor BarTargetColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color", meta = (EditCondition = "bShowEnergyBar"))
	FLinearColor BarFillColor;
};
