#include "Stellar/StarLight.h"

FPlanetSunLight StarLightMath::CombinedSunLight(const FVector& PlanetLocation, TConstArrayView<FStarLightSource> Stars)
{
	FPlanetSunLight Sun;
	for (const FStarLightSource& Star : Stars)
	{
		Sun.Direction += (Star.Location - PlanetLocation).GetSafeNormal() * FLinearColor(Star.Illuminance).GetLuminance();
		Sun.Illuminance += Star.Illuminance;
	}
	Sun.Direction = Sun.Direction.GetSafeNormal();
	return Sun;
}
