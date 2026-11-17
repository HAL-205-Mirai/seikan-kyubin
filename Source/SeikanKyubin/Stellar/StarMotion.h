#pragma once

#include "CoreMinimal.h"
#include "StarMotion.generated.h"

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FStarMotion
{
	GENERATED_BODY()

	/** Spin or sway axis in the star's own space, after InitialTransform's rotation; a zero vector uses +Z. */
	UPROPERTY(EditAnywhere, Category="Motion") FVector SpinAxis = FVector::UpVector;
	/** Degrees per second around SpinAxis; negative spins the other way, 0 stops. Ignored while the star sways. */
	UPROPERTY(EditAnywhere, Category="Motion") float SpinSpeedDegS = 0.f;
	/** Above 0, the star rocks this many degrees each way around SpinAxis instead of spinning. */
	UPROPERTY(EditAnywhere, Category="Motion", meta=(ClampMin="0")) float SwayAmplitudeDeg = 0.f;
	/** Seconds for one full sway, there and back. */
	UPROPERTY(EditAnywhere, Category="Motion", meta=(EditCondition="SwayAmplitudeDeg > 0")) float SwayPeriodS = 10.5f;
	/** Degrees per second around the system actor's Z axis, through the star's initial location; positive moves from +X towards +Y. */
	UPROPERTY(EditAnywhere, Category="Motion") float OrbitalSpeedDegS = 0.f;
};
