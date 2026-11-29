#include "UI/HudHeadingWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	constexpr float HeadingCenterX = 480.f;
	constexpr float RulerHalfWidth = 140.6f;
	constexpr float SlotDegrees = 9.f;
	constexpr float CaretTipY = 84.4f;
}

UHudHeadingWidget::UHudHeadingWidget()
{
	DesignOrigin = FVector2f(330.f, 36.f);
	NaturalSize = FVector2f(300.f, 60.f);
	HeadingFont = MakeHudFont(10.5f, 0, true);
	CompassFont = MakeHudFont(8.25f, 0, true);

	const FHudColors Palette;
	TickColor = Palette.Ink;
	CompassLabelColor = Palette.Muted;
	HeadingColor = Palette.Hot;
	CaretFillColor = Palette.Background;
	CaretLineColor = Palette.Ink;
}

void UHudHeadingWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudFrameInput& Frame = Hud.GetFrame();
	if (Frame.Mode == EHudMode::FreeCam)
	{
		return;
	}
	const FSlateFontInfo Compass = ResolveFont(Hud, CompassFont);

	// Ruler: fixed slots of 9 degrees, only the majors (every 45) labelled. Ticks grow upward from TickGap above the caret tip.
	const float TickBaseY = CaretTipY - TickGap;
	const float MajorTopY = TickBaseY - MajorTickLength;
	const float PixelsPerDegree = FMath::Max(TickSpacing, 2.f) / SlotDegrees;
	const float HalfSpanDegrees = FMath::Min(RulerHalfWidth / PixelsPerDegree, 179.f);
	const float Yaw = FMath::Fmod(FMath::Fmod(Frame.HeadingDeg, 360.f) + 360.f, 360.f);
	const float First = FMath::CeilToFloat((Yaw - HalfSpanDegrees) / SlotDegrees) * SlotDegrees;
	const float Last = FMath::FloorToFloat((Yaw + HalfSpanDegrees) / SlotDegrees) * SlotDegrees;
	for (float Value = First; Value <= Last + KINDA_SMALL_NUMBER; Value += SlotDegrees)
	{
		const float X = HeadingCenterX + FHudMath::Wrap180(Value - Yaw) * PixelsPerDegree;
		const float Remainder = FMath::Fmod(FMath::Fmod(Value, 45.f) + 45.f, 45.f);
		const bool bMajor = FMath::Abs(Remainder) < 0.01f || FMath::Abs(Remainder - 45.f) < 0.01f;
		Painter.Lines(Layer, { Place(X, TickBaseY), Place(X, bMajor ? MajorTopY : TickBaseY - MinorTickLength) }, bMajor ? TickColor : TickColor.CopyWithNewOpacity(TickColor.A * 0.65f), TickThickness);
		if (bMajor)
		{
			const FString Label = FHudFormat::Compass(Value);
			const FVector2f LabelBottom = Place(X, MajorTopY - CompassLabelGap);
			Painter.TextCenter(Layer, Label, Compass, LabelBottom - FVector2f(0.f, Painter.Measure(Label, Compass).Y * 0.5f), CompassLabelColor);
		}
	}

	Painter.TextCenter(Layer, FHudFormat::Heading(Frame.HeadingDeg), ResolveFont(Hud, HeadingFont), Place(HeadingCenterX, 48.f), HeadingColor);

	const FVector2f Tip = Place(HeadingCenterX, CaretTipY);
	const TArray<FVector2f> Caret = { Tip + FVector2f(-5.f, 6.1f), Tip + FVector2f(5.f, 6.1f), Tip };
	Painter.Fill(Layer, Caret, CaretFillColor);
	Painter.ClosedLoop(Layer, Caret, CaretLineColor, CaretThickness);
}
