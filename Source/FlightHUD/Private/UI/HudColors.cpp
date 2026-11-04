#include "UI/HudColors.h"

FLinearColor FHudColors::Hex(uint32 Rgb, float Alpha)
{
	const FColor Srgb(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb));
	return FLinearColor::FromSRGBColor(Srgb).CopyWithNewOpacity(Alpha);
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
