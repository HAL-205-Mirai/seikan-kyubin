#include "UI/HudCargoWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"

namespace
{
	constexpr float GlowSpread = 8.f;
	constexpr int32 GlowRings = 4;
	constexpr float LabelGap = 6.f;
}

UHudCargoWidget::UHudCargoWidget()
{
	ValueFont = MakeHudFont(18.f, 40, false);
	LabelFont = MakeHudFont(7.5f, 160, false);

	const FHudColors Palette;
	BoxFillColor = Palette.CargoBoxFill;
	EdgeColor = Palette.Line;
	ValueColor = Palette.Ink;
	LabelColor = Palette.Muted;
	FullLoadColor = Palette.FullLoad;
}

void UHudCargoWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudFrameInput& Frame = Hud.GetFrame();
	const FSlateFontInfo Value = ResolveFont(Hud, ValueFont, ValueFontRole);
	const FSlateFontInfo Label = ResolveFont(Hud, LabelFont, LabelFontRole);

	const FString LabelText = FString::Printf(TEXT("CARGO / %d"), Frame.CargoMax);
	const FString ValueText = FString::Printf(TEXT("%d/%d"), Frame.CargoCount, Frame.CargoMax);
	const FVector2f ValueSize = Painter.Measure(ValueText, Value);

	const FVector2f BoxMax(Geometry.GetLocalSize());
	const FVector2f BoxMin = BoxMax - FVector2f(FMath::Max(MinBoxWidth, ValueSize.X + 20.f), ValueSize.Y + 2.f);
	const auto Outline = [&BoxMin, &BoxMax](float Spread)
	{
		const FVector2f Grow(Spread, Spread);
		return TArray<FVector2f>{ BoxMin - Grow, FVector2f(BoxMax.X + Spread, BoxMin.Y - Spread), BoxMax + Grow, FVector2f(BoxMin.X - Spread, BoxMax.Y + Spread) };
	};

	// Growing outlines stand in for a glow.
	if (Frame.bCargoFull)
	{
		for (int32 Ring = GlowRings; Ring >= 1; --Ring)
		{
			const FLinearColor Glow = FullLoadColor.CopyWithNewOpacity(FullLoadColor.A * 0.65f * (1.f - 0.25f * (Ring - 1)));
			Painter.ClosedLoop(Layer, Outline(GlowSpread * Ring / GlowRings), Glow, GlowThickness);
		}
	}

	Painter.Rect(Layer, BoxMin, BoxMax, BoxFillColor);
	Painter.ClosedLoop(Layer, Outline(0.f), Frame.bCargoFull ? FullLoadColor : EdgeColor, EdgeThickness);
	Painter.Text(Layer, ValueText, Value, FVector2f((BoxMin.X + BoxMax.X - ValueSize.X) * 0.5f, BoxMin.Y + 1.f), Frame.bCargoFull ? FullLoadColor : ValueColor);

	const FVector2f LabelSize = Painter.Measure(LabelText, Label);
	Painter.Text(Layer, LabelText, Label, FVector2f(BoxMax.X - LabelSize.X, BoxMin.Y - LabelGap - LabelSize.Y), LabelColor);
}
