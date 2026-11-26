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

	/** Appends a quadratic curve; Out must already end at its start point. */
	void AppendQuad(TArray<FVector2f>& Out, const FVector2f& Control, const FVector2f& To, int32 Segments)
	{
		const FVector2f From = Out.Last();
		for (int32 Step = 1; Step <= Segments; ++Step)
		{
			const float T = float(Step) / float(Segments);
			const float U = 1.f - T;
			Out.Add(From * (U * U) + Control * (2.f * U * T) + To * (T * T));
		}
	}
}

UHudAimOverlayWidget::UHudAimOverlayWidget()
{
	TrackLabelFont = MakeHudFont(7.125f, 160, true);

	const FHudColors Palette;
	CrosshairColor = Palette.Hot;
	CrosshairShadowColor = Palette.Background;
	TrackFrameColor = Palette.BluePale.CopyWithNewOpacity(0.55f);
	TrackLabelColor = Palette.Blue;
	RingAcquiringColor = Palette.RingAcquiring;
	RingLockedColor = Palette.RingLocked;
}

void UHudAimOverlayWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	if (Hud.GetFrame().Mode == EHudMode::Flight || Hud.GetMetrics().S <= 0.f)
	{
		return;
	}
	PaintCrosshair(Hud, Painter, Layer, Geometry);
	PaintTrackFrame(Hud, Painter, Layer, Geometry);
	PaintRings(Hud, Painter, Layer, Geometry);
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

void UHudAimOverlayWidget::PaintTrackFrame(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const
{
	const FHudMetrics& M = Hud.GetMetrics();
	const FLinearColor& Color = TrackFrameColor;
	const float Thickness = M.ScreenLen(TrackFrameThickness);

	const FVector2f Center = ScreenToLocal(Geometry, M, M.ViewportPx.X * 0.5f, M.ViewportPx.Y * 0.5f);
	const float Left = Center.X - M.DesignLen(FHudAimFrame::HalfWidth);
	const float Right = Center.X + M.DesignLen(FHudAimFrame::HalfWidth);
	const float Top = Center.Y - M.DesignLen(FHudAimFrame::HalfHeight);
	const float Bottom = Center.Y + M.DesignLen(FHudAimFrame::HalfHeight);
	const float Corner = M.DesignLen(FHudAimFrame::Corner);

	// Only the two side brackets: a top corner, a straight edge, a bottom corner.
	TArray<FVector2f> LeftBracket = { FVector2f(Left + 2.f * Corner, Top), FVector2f(Left + Corner, Top) };
	AppendQuad(LeftBracket, FVector2f(Left, Top), FVector2f(Left, Top + Corner), 8);
	LeftBracket.Add(FVector2f(Left, Bottom - Corner));
	AppendQuad(LeftBracket, FVector2f(Left, Bottom), FVector2f(Left + Corner, Bottom), 8);
	LeftBracket.Add(FVector2f(Left + 2.f * Corner, Bottom));
	Painter.Lines(Layer, MoveTemp(LeftBracket), Color, Thickness);

	TArray<FVector2f> RightBracket = { FVector2f(Right - 2.f * Corner, Top), FVector2f(Right - Corner, Top) };
	AppendQuad(RightBracket, FVector2f(Right, Top), FVector2f(Right, Top + Corner), 8);
	RightBracket.Add(FVector2f(Right, Bottom - Corner));
	AppendQuad(RightBracket, FVector2f(Right, Bottom), FVector2f(Right - Corner, Bottom), 8);
	RightBracket.Add(FVector2f(Right - 2.f * Corner, Bottom));
	Painter.Lines(Layer, MoveTemp(RightBracket), Color, Thickness);

	FSlateFontInfo Label = ResolveFont(Hud, TrackLabelFont, TrackLabelFontRole);
	Label.Size = M.FontSize(Label.Size);
	Painter.TextCenter(Layer, TEXT("TRACK"), Label, FVector2f(Center.X, Center.Y - M.DesignLen(89.25f)), TrackLabelColor);
}

void UHudAimOverlayWidget::PaintRings(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry) const
{
	const FHudMetrics& M = Hud.GetMetrics();
	const float Thickness = M.ScreenLen(RingThickness);

	for (const FHudAimRing& Ring : Hud.GetAim().Rings)
	{
		if (!FMath::IsFinite(Ring.ScreenPos.X) || !FMath::IsFinite(Ring.ScreenPos.Y))
		{
			continue;
		}
		const FVector2f Center = ScreenToLocal(Geometry, M, Ring.ScreenPos.X, Ring.ScreenPos.Y);
		// The whole reticle scales together, as one group; only the line width stays.
		const float AcquireScale = FHudAimState::Scale(Ring.Age);
		const float Radius = M.ScreenLen(FHudAimState::Radius(Ring.ProjectedRadiusPx, RingSizeRatio)) * AcquireScale;
		const float SpikeHalf = M.ScreenLen(10.f) * AcquireScale;
		const float Spin = FHudAimState::Spin(Ring.Age);
		const FLinearColor& Base = FHudAimState::IsLocked(Ring.Age) ? RingLockedColor : RingAcquiringColor;
		const FLinearColor Color = Base.CopyWithNewOpacity(Base.A * FHudAimState::Opacity(Ring.Age));

		for (int32 Arc = 0; Arc < 4; ++Arc)
		{
			TArray<FVector2f> Points;
			Points.Reserve(9);
			for (int32 Step = 0; Step <= 8; ++Step)
			{
				Points.Add(Polar(Center, Radius, Arc * 90.f + Spin - 38.f + 76.f * Step / 8.f));
			}
			Painter.Lines(Layer, MoveTemp(Points), Color, Thickness);
		}
		for (int32 Spike = 0; Spike < 4; ++Spike)
		{
			const float Degrees = 45.f * (2 * Spike + 1) + Spin;
			Painter.Lines(Layer, { Polar(Center, Radius - SpikeHalf, Degrees), Polar(Center, Radius + SpikeHalf, Degrees) }, Color, Thickness);
		}

		const float Cross = M.ScreenLen(5.f) * AcquireScale;
		Painter.Lines(Layer, { Center - FVector2f(Cross, 0.f), Center + FVector2f(Cross, 0.f) }, Color, Thickness);
		Painter.Lines(Layer, { Center - FVector2f(0.f, Cross), Center + FVector2f(0.f, Cross) }, Color, Thickness);
	}
}
