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
}
