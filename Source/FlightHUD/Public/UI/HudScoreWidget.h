#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudScoreWidget.generated.h"

/** The score caption and the running total, right aligned. */
UCLASS()
class FLIGHTHUD_API UHudScoreWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudScoreWidget();

	/** Window-space absolute position the settle ghost lands on: the total's right edge, its vertical middle. */
	FVector2f GetGhostLandingAbsolute() const;

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD")
	FText Label;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo LabelFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo ValueFont;

	/** From the bottom of the label's line box to the top of the total's, in local pixels; negative pulls it up. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float LabelValueGap = -2.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor LabelColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor ValueColor;

	/** Written by the last paint: the total's right edge, its vertical middle. */
	mutable FVector2f GhostLandingLocal = FVector2f::ZeroVector;
};
