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

FVector StarLightMath::AttenuatedIlluminance(const FStarLightSource& Star, float AttenuationRadius, float FalloffExponent, const FVector& Location)
{
	if (AttenuationRadius <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const double DistanceShareSquared = FVector::DistSquared(Star.Location, Location) / FMath::Square(static_cast<double>(AttenuationRadius));
	return Star.Illuminance * FMath::Pow(1.0 - FMath::Min(DistanceShareSquared, 1.0), static_cast<double>(FalloffExponent));
}
