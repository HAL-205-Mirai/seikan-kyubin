#pragma once

#include "CoreMinimal.h"
#include "World/SolarSystemPreset.h"

struct FPlanetLayout
{
	FString Id;
	/** Golden verification value for the specs; runtime placement reads OrbitAngleDegrees instead. */
	FVector Position = FVector::ZeroVector;
	float VisualRadius = 0.f;
	float CollisionRadius = 0.f;
	float OrbitRadius = 0.f;
	/** The orbit angle the planet actor places itself at; it does not depend on the actor location. */
	float OrbitAngleDegrees = 0.f;
	FVector OrbitNormal = FVector::UpVector;
	FLinearColor Color = FLinearColor::White;
};

namespace SolarSystemLayout
{
	SEIKANKYUBIN_API TArray<FPlanetLayout> GenerateSolarSystemLayout(
		const FSolarSystemGeneratorDefaults& GeneratorDefaults, uint32 Seed);

	/**
	 * The single orbit-math implementation shared by the layout generator, AOrbitActor and
	 * APlanetActor: a world point on the orbit plane, at AngleDegrees from the orbit basis axis.
	 */
	SEIKANKYUBIN_API FVector OrbitPointAtAngle(
		const FVector& Center, double OrbitRadius, const FVector& OrbitNormal, double AngleDegrees);

	/**
	 * The inverse of OrbitPointAtAngle: the angle in [-180, 180] of WorldPoint seen from Center,
	 * measured against the orbit basis. Only the in-plane component of WorldPoint matters, so an
	 * off-plane point reads the angle of its projection. A zero normal has no plane and uses +Z.
	 */
	SEIKANKYUBIN_API float OrbitAngleAtPoint(
		const FVector& Center, const FVector& OrbitNormal, const FVector& WorldPoint);
}
