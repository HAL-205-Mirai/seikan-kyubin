#include "UI/HudStyle.h"

namespace
{
	FLinearColor Hex(uint32 Rgb, float Alpha = 1.f)
	{
		const FColor Srgb(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb));
		return FLinearColor::FromSRGBColor(Srgb).CopyWithNewOpacity(Alpha);
	}

	FHudFontSpec FontSpec(float Size, float Tracking, float Outline, bool bScreenPx = false)
	{
		FHudFontSpec Spec;
		Spec.Size = Size;
		Spec.Tracking = Tracking;
		Spec.Outline = Outline;
		Spec.bScreenPx = bScreenPx;
		return Spec;
	}
}

FHudColors::FHudColors()
{
	const FLinearColor InkColor = Hex(0x7cff8a);
	Ink = InkColor;
	Hot = Hex(0xd6ffde);
	Muted = InkColor.CopyWithNewOpacity(0.68f);
	Line = InkColor.CopyWithNewOpacity(0.75f);
	Background = Hex(0x050814);
	Blue = Hex(0x7fd8ff);
	BluePale = Hex(0xbfe6ff);
	RingAcquiring = Hex(0x8fe0ff);
	RingLocked = InkColor;
	Interrupt = Hex(0xff6b6b);
	BarTrack = InkColor.CopyWithNewOpacity(0.1f);
	BarDesired = InkColor.CopyWithNewOpacity(0.3f);
	FullLoad = Hex(0xffffff);
	CargoBoxFill = Background.CopyWithNewOpacity(0.35f);
}

UHudStyle::UHudStyle()
{
	// Contract §4: size, tracking in em, outline weight (0 = none), and whether the size is screen pixels.
	Typography.Heading = FontSpec(14.f, 0.f, 0.7f);
	Typography.Readout = FontSpec(14.f, 0.f, 0.7f);
	Typography.Compass = FontSpec(11.f, 0.f, 0.7f);
	Typography.TickLabel = FontSpec(10.f, 0.f, 0.7f);
	Typography.Caption = FontSpec(9.5f, 0.f, 0.7f);
	Typography.ScoreLabel = FontSpec(9.5f, 0.12f, 0.8f);
	Typography.ScoreValue = FontSpec(22.f, 0.02f, 1.f);
	Typography.Combo = FontSpec(14.f, 0.02f, 0.8f);
	Typography.Settle = FontSpec(14.f, 0.02f, 0.8f);
	Typography.Event = FontSpec(8.f, 0.05f, 0.8f);
	// The TRACK label is 9.5 * s pixels, so it is design-sized like the rest of the s-scaled layer, not a corner label.
	Typography.TrackLabel = FontSpec(9.5f, 0.16f, 0.8f);
	Typography.CargoValue = FontSpec(24.f, 0.04f, 0.f, true);
	Typography.CargoLabel = FontSpec(10.f, 0.16f, 0.f, true);
	Typography.Mode = FontSpec(10.f, 0.14f, 0.f, true);
	Typography.Status = FontSpec(10.f, 0.05f, 0.f, true);
}

const FHudFontSpec& UHudStyle::GetFontSpec(EHudFont Id) const
{
	switch (Id)
	{
	case EHudFont::Heading:
		return Typography.Heading;
	case EHudFont::Readout:
		return Typography.Readout;
	case EHudFont::Compass:
		return Typography.Compass;
	case EHudFont::TickLabel:
		return Typography.TickLabel;
	case EHudFont::Caption:
		return Typography.Caption;
	case EHudFont::ScoreLabel:
		return Typography.ScoreLabel;
	case EHudFont::ScoreValue:
		return Typography.ScoreValue;
	case EHudFont::Combo:
		return Typography.Combo;
	case EHudFont::Settle:
		return Typography.Settle;
	case EHudFont::Event:
		return Typography.Event;
	case EHudFont::TrackLabel:
		return Typography.TrackLabel;
	case EHudFont::CargoValue:
		return Typography.CargoValue;
	case EHudFont::CargoLabel:
		return Typography.CargoLabel;
	case EHudFont::Mode:
		return Typography.Mode;
	case EHudFont::Status:
		return Typography.Status;
	case EHudFont::Count:
		break;
	}
	return Typography.Heading;
}
