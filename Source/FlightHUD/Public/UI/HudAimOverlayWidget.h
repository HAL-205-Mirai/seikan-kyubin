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
 * Crosshair, TRACK frame and target rings. They follow screen positions that change every frame, so this element
 * covers the whole screen and works in screen pixels; its slot must fill the HUD.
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
	void PaintTrackFrame(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const;
	void PaintRings(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const;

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

	/** Size in points at the 960 x 540 design scale; the HUD's scale is applied on top. */
	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TrackLabelFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName TrackLabelFontRole = TEXT("Tag");

	/** Screen pixels; the overlay does not sit inside the design scale. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float TrackFrameThickness = 1.2f;

	/** Screen pixels; the overlay does not sit inside the design scale. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float RingThickness = 1.2f;

	/** The ring's radius over the planet's on-screen radius, before the 6 px clearance; 2 is twice the planet's size. */
	UPROPERTY(EditAnywhere, Category = "HUD|Ring", meta = (ClampMin = 1))
	float RingSizeRatio = 2.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CrosshairColor;

	/** Drawn one pixel below the crosshair. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor CrosshairShadowColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TrackFrameColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TrackLabelColor;

	/** Ring colours; the ring's own fade scales their alpha. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor RingAcquiringColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor RingLockedColor;
};
