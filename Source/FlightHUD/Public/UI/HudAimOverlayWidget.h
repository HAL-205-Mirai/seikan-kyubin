#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudAimOverlayWidget.generated.h"

UENUM(BlueprintType)
enum class EHudCrosshairStyle : uint8
{
	Cross,
	Circle,
};

/**
 * The crosshair at the viewport centre. This element covers the whole screen and works in screen pixels; its slot
 * must fill the HUD.
 */
UCLASS()
class FLIGHTHUD_API UHudAimOverlayWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudAimOverlayWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	void PaintCrosshair(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const;

	UPROPERTY(EditAnywhere, Category = "HUD|Crosshair")
	EHudCrosshairStyle CrosshairStyle = EHudCrosshairStyle::Cross;

	/** End to end of each bar, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Crosshair", meta = (ClampMin = 0, EditCondition = "CrosshairStyle == EHudCrosshairStyle::Cross"))
	float CrosshairLength = 14.f;

	/** In design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Crosshair", meta = (ClampMin = 0, EditCondition = "CrosshairStyle == EHudCrosshairStyle::Circle"))
	float CrosshairRadius = 7.f;

	/** Bar or circle line, in design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Crosshair", meta = (ClampMin = 0))
	float CrosshairThickness = 1.5f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CrosshairColor;

	/** Drawn one pixel below the crosshair. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CrosshairShadowColor;
};
