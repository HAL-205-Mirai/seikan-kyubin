#pragma once

#include "CoreMinimal.h"
#include "StarLight.generated.h"

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FStarLight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Light") FLinearColor Color = FLinearColor::White;
	/** Brightness on a surface that faces the star, at the star; it fades to 0 at AttenuationRadius. 3 matches a 3 lux directional light. */
	UPROPERTY(EditAnywhere, Category="Light", meta=(ClampMin="0")) float Intensity = 3.f;
	/** Nothing farther than this from the star, in cm, receives its light. */
	UPROPERTY(EditAnywhere, Category="Light", meta=(ClampMin="0", Units="cm")) float AttenuationRadius = 100000.f;
	/** The star's light draws shadows in six directions; turn it off to save that cost. */
	UPROPERTY(EditAnywhere, Category="Light") bool bCastShadows = true;
};

/** One star as a planet's materials see it. */
struct FStarLightSource
{
	FVector Location = FVector::ZeroVector;
	/** Linear RGB: colour times intensity. */
	FVector Illuminance = FVector::ZeroVector;
};

/** The single sun a planet's materials shade with; all zero without a star. */
struct FPlanetSunLight
{
	/** World space, from the planet towards the sun. */
	FVector Direction = FVector::ZeroVector;
	FVector Illuminance = FVector::ZeroVector;
};

namespace StarLightMath
{
	/** Several stars become one sun: directions are weighted by luminance and illuminances add. */
	SEIKANKYUBIN_API FPlanetSunLight CombinedSunLight(const FVector& PlanetLocation, TConstArrayView<FStarLightSource> Stars);
}
