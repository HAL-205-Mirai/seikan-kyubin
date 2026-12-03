#include "UI/HudScoreWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	constexpr float RightX = 777.2f;
	constexpr float LabelTop = 100.5f;
}

UHudScoreWidget::UHudScoreWidget()
{
	DesignOrigin = FVector2f(690.f, 95.f);
	NaturalSize = FVector2f(90.f, 40.f);
	Label = FText::FromString(TEXT("SCORE"));
	LabelFont = MakeHudFont(7.125f, 120, true);
	ValueFont = MakeHudFont(16.5f, 20, true);

	const FHudColors Palette;
	LabelColor = Palette.Muted;
	ValueColor = Palette.Hot;
}

TOptional<FVector2f> UHudScoreWidget::GetGhostLandingAbsolute() const
{
	if (!GhostLandingLocal.IsSet())
	{
		return {};
	}
	// Window space, the same space HudComboWidget converts back from with its paint geometry.
	return FVector2f(GetPaintSpaceGeometry().LocalToAbsolute(FVector2D(*GhostLandingLocal)));
}

void UHudScoreWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FSlateFontInfo LabelInfo = ResolveFont(Hud, LabelFont, LabelFontRole);
	const FSlateFontInfo ValueInfo = ResolveFont(Hud, ValueFont, ValueFontRole);
	const FString LabelText = Label.ToString();
	const FString ValueText = FHudFormat::Score(Hud.GetCombo().DisplayTotal());

	// The total hangs below the label's measured box, so a larger label pushes it down instead of overlapping it.
	const FVector2f LabelRightTop = Place(RightX, LabelTop);
	const FVector2f ValueRightTop(LabelRightTop.X, LabelRightTop.Y + Painter.Measure(LabelText, LabelInfo).Y + LabelValueGap);
	GhostLandingLocal = ValueRightTop + FVector2f(0.f, Painter.Measure(ValueText, ValueInfo).Y * 0.5f);

	Painter.TextRightTop(Layer, LabelText, LabelInfo, LabelRightTop, LabelColor);
	Painter.TextRightTop(Layer, ValueText, ValueInfo, ValueRightTop, ValueColor);
}
