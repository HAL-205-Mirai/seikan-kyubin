#include "UI/HudRoundIntroWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	// Line centres in design units, from the approved mock-up scaled to the 960 x 540 design space.
	constexpr float RoundIntroCenterX = 480.f;
	constexpr float RoundIntroSubtitleY = 127.f;
	constexpr float RoundIntroTitleY = 167.f;
	constexpr float RoundIntroTimeLimitY = 229.f;
	constexpr float RoundIntroHintY = 275.f;

	/** The stopwatch's side and its gap to the text, as shares of the time limit line's height. */
	constexpr float RoundIntroIconHeightShare = 1.2f;
	constexpr float RoundIntroIconGapShare = 0.35f;
}

UHudRoundIntroWidget::UHudRoundIntroWidget()
{
	DesignOrigin = FVector2f::ZeroVector;
	NaturalSize = FVector2f(FHudMetrics::DesignW, FHudMetrics::DesignH);
	Subtitle = NSLOCTEXT("FlightHUD", "RoundIntroSubtitle", "配達シフト");
	Title = NSLOCTEXT("FlightHUD", "RoundIntroTitle", "業務開始");
	TimeLimitLabel = NSLOCTEXT("FlightHUD", "RoundIntroTimeLimitLabel", "制限時間：");
	Hint = NSLOCTEXT("FlightHUD", "RoundIntroHint", "時間内に出来るだけ多くの荷物を届けよう！");
	SubtitleFont = MakeHudFont(10.5f, 0, true);
	TitleFont = MakeHudFont(30.f, 0, true);
	TimeLimitFont = MakeHudFont(12.f, 0, true);
	HintFont = MakeHudFont(10.5f, 0, true);
}

void UHudRoundIntroWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudRoundIntroState& Intro = Hud.GetRoundIntro();
	if (!Intro.IsShown())
	{
		return;
	}
	Painter.TextCenter(Layer, Subtitle.ToString(), ResolveFont(Hud, SubtitleFont, SubtitleFontRole), Place(RoundIntroCenterX, RoundIntroSubtitleY),
		TextColor.CopyWithNewOpacity(TextColor.A * Intro.SubtitleOpacity()));
	PaintTitle(Hud, Painter, Layer, Place);
	PaintTimeLimit(Hud, Painter, Layer, Place);
	Painter.TextCenter(Layer, Hint.ToString(), ResolveFont(Hud, HintFont, HintFontRole), Place(RoundIntroCenterX, RoundIntroHintY),
		TextColor.CopyWithNewOpacity(TextColor.A * Intro.HintOpacity()));
}

void UHudRoundIntroWidget::PaintTitle(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const
{
	const FHudRoundIntroState& Intro = Hud.GetRoundIntro();
	const FString Text = Title.ToString();
	const FSlateFontInfo Font = ResolveFont(Hud, TitleFont, TitleFontRole);
	const FVector2f Shake = Intro.TitleShakeOffset();
	const FVector2f Center = Place(RoundIntroCenterX + Shake.X, RoundIntroTitleY + Shake.Y);

	// As the banner: fill-only copies, the furthest first, so their outlines do not stack behind the title.
	FSlateFontInfo TrailFont = Font;
	TrailFont.OutlineSettings.OutlineSize = 0;
	for (int32 Copy = Intro.Slam.TrailCount; Copy >= 1; --Copy)
	{
		if (const float Opacity = Intro.TitleTrailOpacity(Copy); Opacity > 0.f)
		{
			Painter.TextCenter(Layer, Text, TrailFont, Center, TextColor.CopyWithNewOpacity(TextColor.A * Opacity), Intro.TitleTrailScale(Copy));
		}
	}
	Painter.TextCenter(Layer, Text, Font, Center, TextColor.CopyWithNewOpacity(TextColor.A * Intro.TitleOpacity()), Intro.TitleScale());
}

void UHudRoundIntroWidget::PaintTimeLimit(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const
{
	const FLinearColor Color = TextColor.CopyWithNewOpacity(TextColor.A * Hud.GetRoundIntro().InfoOpacity());
	const FSlateFontInfo Font = ResolveFont(Hud, TimeLimitFont, TimeLimitFontRole);
	const FString Text = TimeLimitLabel.ToString() + FHudFormat::TimeLimit(Hud.GetFrame().RoundDurationS);
	const FVector2f TextSize = Painter.Measure(Text, Font);
	const float IconSide = TextSize.Y * RoundIntroIconHeightShare;
	const float IconGap = TextSize.Y * RoundIntroIconGapShare;

	const FVector2f Center = Place(RoundIntroCenterX, RoundIntroTimeLimitY);
	const float Left = Center.X - (IconSide + IconGap + TextSize.X) * 0.5f;
	if (StopwatchIcon.GetResourceObject())
	{
		Painter.Image(Layer, StopwatchIcon, FVector2f(Left, Center.Y - IconSide * 0.5f), FVector2f(IconSide, IconSide), Color);
	}
	Painter.TextLeftCenter(Layer, Text, Font, FVector2f(Left + IconSide + IconGap, Center.Y), Color);
}
