#include "UI/HudBannerWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	constexpr float BannerCenterX = FHudComboState::RowX;
	constexpr float BannerCenterY = 392.f;
}

UHudBannerWidget::UHudBannerWidget()
{
	DesignOrigin = FVector2f(BannerCenterX - 200.f, BannerCenterY - 30.f);
	NaturalSize = FVector2f(400.f, 60.f);
	BannerFont = MakeHudFont(18.f, 0, true);

	Pickup = { NSLOCTEXT("FlightHUD", "BannerPickup", "配達開始"), FLinearColor(0.15f, 0.45f, 1.f) };
	Delivery = { NSLOCTEXT("FlightHUD", "BannerDelivery", "配達成功"), FHudColors::Hex(0x35c892) };
	PerfectDelivery = { NSLOCTEXT("FlightHUD", "BannerPerfectDelivery", "パーフェクト配達"), FHudColors::Hex(0xf2c84b) };
	RulePickup = { NSLOCTEXT("FlightHUD", "BannerRulePickup", "冷凍便開始"), FHudColors::Hex(0x4dd8ff) };
	RuleFailedDelivery = { NSLOCTEXT("FlightHUD", "BannerRuleFailedDelivery", "納品"), FHudColors::Hex(0xff6b6b) };
	TimeLimitPickup = { NSLOCTEXT("FlightHUD", "BannerTimeLimitPickup", "特急便開始"), FHudColors::Hex(0xffb347) };
}

const FHudBannerLook& UHudBannerWidget::LookOf(EHudBannerKind Kind) const
{
	switch (Kind)
	{
	case EHudBannerKind::Pickup:
		return Pickup;
	case EHudBannerKind::Delivery:
		return Delivery;
	case EHudBannerKind::RulePickup:
		return RulePickup;
	case EHudBannerKind::RuleFailedDelivery:
		return RuleFailedDelivery;
	case EHudBannerKind::TimeLimitPickup:
		return TimeLimitPickup;
	default:
		return PerfectDelivery;
	}
}

void UHudBannerWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudBannerState& Banner = Hud.GetBanner();
	if (!Banner.Kind)
	{
		return;
	}
	const FHudBannerLook& Look = LookOf(*Banner.Kind);
	const FString Text = (Banner.Text.IsEmpty() ? Look.Text : Banner.Text).ToString();
	const FSlateFontInfo Font = ResolveFont(Hud, BannerFont, BannerFontRole);
	const FVector2f Shake = Banner.ShakeOffset();
	const FVector2f Center = Place(BannerCenterX + Shake.X, BannerCenterY + Shake.Y);
	const auto Faded = [&Look](float Opacity) { return Look.Color.CopyWithNewOpacity(Look.Color.A * Opacity); };

	// The copies are fill only: their outlines would stack into a dark smear behind the title.
	FSlateFontInfo TrailFont = Font;
	TrailFont.OutlineSettings.OutlineSize = 0;
	// The furthest copy first, so each nearer one and then the title paint over it.
	for (int32 Copy = Banner.Tuning.TrailCount; Copy >= 1; --Copy)
	{
		if (const float Opacity = Banner.TrailOpacity(Copy); Opacity > 0.f)
		{
			Painter.TextCenter(Layer, Text, TrailFont, Center, Faded(Opacity), Banner.TrailScale(Copy));
		}
	}
	Painter.TextCenter(Layer, Text, Font, Center, Faded(Banner.Opacity()), Banner.Scale());
}
