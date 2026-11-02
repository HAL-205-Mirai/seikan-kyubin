#include "World/SolarSystemPreset.h"

namespace SolarSystemPresetPrivate
{
	const TCHAR* const PaletteHex[] = {
		TEXT("#35b9ce"),
		TEXT("#ef9451"),
		TEXT("#8a7bdf"),
		TEXT("#71bd72"),
		TEXT("#e46f98"),
		TEXT("#e1c962"),
		TEXT("#5287df"),
		TEXT("#c2dadb"),
		TEXT("#c85b52"),
		TEXT("#9ea85d"),
	};
}

FBodyPreset::FBodyPreset()
{
	// Only the star ships a haze; a planet opts in by enabling it on its preset entry.
	GlowHaze.bEnabled = false;
}

USolarSystemPreset::USolarSystemPreset()
{
	GeneratorDefaults.OrbitRadii = {
		2400.f, 4000.f, 5800.f, 7800.f, 10000.f, 12400.f, 15000.f, 17800.f, 20800.f, 24000.f};

	for (const TCHAR* Hex : SolarSystemPresetPrivate::PaletteHex)
	{
		GeneratorDefaults.Palette.Add(FLinearColor::FromSRGBColor(FColor::FromHex(Hex)));
	}

	CentralBody.BodyId = FName(TEXT("star"));
	CentralBody.bIsStar = true;

	// The star's glow: a bright core and a wider, dimmer haze. Both carry an authored colour instead
	// of a tint of the body colour, so a star is not rendered in its own white.
	CentralBody.Glow.Extent = 3.f;
	CentralBody.Glow.Intensity = 0.9f;
	CentralBody.Glow.Power = 2.2f;
	CentralBody.Glow.InnerRatio = 0.f;
	CentralBody.Glow.FadeStrength = 1.f;
	CentralBody.Glow.Color = FLinearColor::FromSRGBColor(FColor(0xFF, 0xB4, 0x5C));
	CentralBody.Glow.bTintFromBodyColor = false;
	CentralBody.Glow.bEnabled = true;

	CentralBody.GlowHaze.Extent = 6.f;
	CentralBody.GlowHaze.Intensity = 0.22f;
	CentralBody.GlowHaze.Power = 2.2f;
	CentralBody.GlowHaze.InnerRatio = 0.f;
	CentralBody.GlowHaze.FadeStrength = 1.f;
	CentralBody.GlowHaze.Color = FLinearColor::FromSRGBColor(FColor(0xFF, 0x6A, 0x1F));
	CentralBody.GlowHaze.bTintFromBodyColor = false;
	CentralBody.GlowHaze.bEnabled = true;
}
