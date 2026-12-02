#include "UI/HudRoundTimerWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	// The score slot mirrored about the view's centre (X 480); the text keeps the score's 2.8 inset from the inner edge.
	constexpr float RoundTimerRightX = 265.2f;
	constexpr float RoundTimerLabelTop = 97.5f;
}

UHudRoundTimerWidget::UHudRoundTimerWidget()
{
	DesignOrigin = FVector2f(178.f, 92.f);
	NaturalSize = FVector2f(90.f, 40.f);
	Label = FText::FromString(TEXT("TIME"));
	LabelFont = MakeHudFont(7.125f, 120, true);
	ValueFont = MakeHudFont(16.5f, 20, true);

	const FHudColors Palette;
	LabelColor = Palette.Muted;
	ValueColor = Palette.Hot;
}

void UHudRoundTimerWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FSlateFontInfo LabelInfo = ResolveFont(Hud, LabelFont, LabelFontRole);
	const FSlateFontInfo ValueInfo = ResolveFont(Hud, ValueFont, ValueFontRole);
	const FString LabelText = Label.ToString();
	const FString ValueText = FHudFormat::RoundTime(Hud.GetFrame().RoundTimeLeftS);

	const FVector2f LabelRightTop = Place(RoundTimerRightX, RoundTimerLabelTop);
	const FVector2f ValueRightTop(LabelRightTop.X, LabelRightTop.Y + Painter.Measure(LabelText, LabelInfo).Y + LabelValueGap);

	Painter.TextRightTop(Layer, LabelText, LabelInfo, LabelRightTop, LabelColor);
	Painter.TextRightTop(Layer, ValueText, ValueInfo, ValueRightTop, ValueColor);
}
