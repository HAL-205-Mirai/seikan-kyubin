#include "UI/HudAimOverlayWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	/** AbsoluteToLocal also removes this slot's own offset inside the HUD. */
	FVector2f ScreenToLocal(const FGeometry& Geometry, const FHudMetrics& M, float X, float Y)
	{
		return FVector2f(Geometry.AbsoluteToLocal(M.ScreenToAbsolute(X, Y)));
	}

	FVector2f Polar(const FVector2f& Center, float Radius, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return Center + FVector2f(FMath::Cos(Radians), FMath::Sin(Radians)) * Radius;
	}
}

UHudAimOverlayWidget::UHudAimOverlayWidget()
{
	const FHudColors Palette;
	CrosshairColor = Palette.Hot;
	CrosshairShadowColor = Palette.Background;
}

void UHudAimOverlayWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	if (Hud.GetFrame().Mode == EHudMode::Flight || Hud.GetMetrics().S <= 0.f)
	{
		return;
	}
	PaintCrosshair(Hud, Painter, Layer, Geometry);
}

void UHudAimOverlayWidget::PaintCrosshair(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const
{
	const FHudMetrics& M = Hud.GetMetrics();
	const FVector2f Center = ScreenToLocal(Geometry, M, M.ViewportPx.X * 0.5f, M.ViewportPx.Y * 0.5f);
	const float Thickness = FMath::Max(M.DesignLen(CrosshairThickness), M.ScreenLen(1.f));
	const FVector2f Shadow(0.f, M.ScreenLen(1.f));

	if (CrosshairStyle == EHudCrosshairStyle::Circle)
	{
		constexpr int32 Segments = 32;
		TArray<FVector2f> Circle;
		Circle.Reserve(Segments + 1);
		for (int32 Step = 0; Step <= Segments; ++Step)
		{
			Circle.Add(Polar(Center, M.DesignLen(CrosshairRadius), 360.f * Step / Segments));
		}
		TArray<FVector2f> CircleShadow = Circle;
		for (FVector2f& Point : CircleShadow)
		{
			Point += Shadow;
		}
		Painter.Lines(Layer, MoveTemp(CircleShadow), CrosshairShadowColor, Thickness);
		Painter.Lines(Layer, MoveTemp(Circle), CrosshairColor, Thickness);
		return;
	}

	const float HalfWidth = M.DesignLen(CrosshairLength) * 0.5f;
	const float HalfThickness = Thickness * 0.5f;

	Painter.Rect(Layer, Center - FVector2f(HalfWidth, HalfThickness) + Shadow, Center + FVector2f(HalfWidth, HalfThickness) + Shadow, CrosshairShadowColor);
	Painter.Rect(Layer, Center - FVector2f(HalfThickness, HalfWidth) + Shadow, Center + FVector2f(HalfThickness, HalfWidth) + Shadow, CrosshairShadowColor);
	Painter.Rect(Layer, Center - FVector2f(HalfWidth, HalfThickness), Center + FVector2f(HalfWidth, HalfThickness), CrosshairColor);
	Painter.Rect(Layer, Center - FVector2f(HalfThickness, HalfWidth), Center + FVector2f(HalfThickness, HalfWidth), CrosshairColor);
}
