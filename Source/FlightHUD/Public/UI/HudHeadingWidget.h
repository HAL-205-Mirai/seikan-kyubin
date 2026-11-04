#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudHeadingWidget.generated.h"

/** Compass ruler, heading number and caret. */
UCLASS()
class FLIGHTHUD_API UHudHeadingWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudHeadingWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo HeadingFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo CompassFont;

	/** Between neighbouring ticks (9 degrees apart), in design units; the ruler's width stays, so a smaller spacing shows more degrees. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 2))
	float TickSpacing = 28.764f;

	/** From the caret tip up to the base of every tick, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float TickGap = 4.9f;

	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float MinorTickLength = 4.5f;

	/** The ticks at N, NE, E and so on; their labels sit above them. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float MajorTickLength = 9.f;

	/** From the top of a major tick up to the bottom of its label, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale")
	float CompassLabelGap = 2.f;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float TickThickness = 1.f;

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float CaretThickness = 1.5f;

	/** Major ticks; minor ticks use it at 65 % of its alpha. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TickColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CompassLabelColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor HeadingColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CaretFillColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CaretLineColor;
};
