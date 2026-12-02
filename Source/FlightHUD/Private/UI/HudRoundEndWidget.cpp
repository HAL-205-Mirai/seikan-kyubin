#include "UI/HudRoundEndWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	// Line centres in design units, from the approved mock-up in the 960 x 540 design space.
	constexpr float RoundEndCenterX = 480.f;
	constexpr float RoundEndSubtitleY = 228.f;
	constexpr float RoundEndTitleY = 270.f;
	constexpr float RoundEndMessageY = 310.f;
}

UHudRoundEndWidget::UHudRoundEndWidget()
{
	DesignOrigin = FVector2f::ZeroVector;
	NaturalSize = FVector2f(FHudMetrics::DesignW, FHudMetrics::DesignH);
	Subtitle = NSLOCTEXT("FlightHUD", "RoundEndSubtitle", "配達シフト");
	Title = NSLOCTEXT("FlightHUD", "RoundEndTitle", "業務終了");
	Message = NSLOCTEXT("FlightHUD", "RoundEndMessage", "お疲れ様でした！");
	SubtitleFont = MakeHudFont(10.5f, 0, true);
	TitleFont = MakeHudFont(30.f, 0, true);
	MessageFont = MakeHudFont(12.f, 0, true);
}

void UHudRoundEndWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudRoundEndState& End = Hud.GetRoundEnd();
	if (!End.IsShown())
	{
		return;
	}
	Painter.TextCenter(Layer, Subtitle.ToString(), ResolveFont(Hud, SubtitleFont, SubtitleFontRole), Place(RoundEndCenterX, RoundEndSubtitleY),
		TextColor.CopyWithNewOpacity(TextColor.A * End.SubtitleOpacity()));
	PaintTitle(Hud, Painter, Layer, Place);
	Painter.TextCenter(Layer, Message.ToString(), ResolveFont(Hud, MessageFont, MessageFontRole), Place(RoundEndCenterX, RoundEndMessageY),
		TextColor.CopyWithNewOpacity(TextColor.A * End.MessageOpacity()));
}

void UHudRoundEndWidget::PaintTitle(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const
{
	const FHudRoundEndState& End = Hud.GetRoundEnd();
	const FString Text = Title.ToString();
	const FSlateFontInfo Font = ResolveFont(Hud, TitleFont, TitleFontRole);
	const FVector2f Shake = End.TitleShakeOffset();
	const FVector2f Center = Place(RoundEndCenterX + Shake.X, RoundEndTitleY + Shake.Y);

	// As the banner: fill-only copies, the furthest first, so their outlines do not stack behind the title.
	FSlateFontInfo TrailFont = Font;
	TrailFont.OutlineSettings.OutlineSize = 0;
	for (int32 Copy = End.Slam.TrailCount; Copy >= 1; --Copy)
	{
		if (const float Opacity = End.TitleTrailOpacity(Copy); Opacity > 0.f)
		{
			Painter.TextCenter(Layer, Text, TrailFont, Center, TextColor.CopyWithNewOpacity(TextColor.A * Opacity), End.TitleTrailScale(Copy));
		}
	}
	Painter.TextCenter(Layer, Text, Font, Center, TextColor.CopyWithNewOpacity(TextColor.A * End.TitleOpacity()), End.TitleScale());
}
