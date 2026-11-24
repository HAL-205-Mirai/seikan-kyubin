#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CargoShotMotion.generated.h"

/**
 * How cargo a shooting gate launches flies to its planet. Times are game seconds.
 * The defaults have no effect (the cargo lands at once): every tuned value belongs in the asset, and IsDataValid
 * rejects a motion left at them.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoShotMotion : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Flight speed in cm per game second; the flight takes distance / SpeedCmS, clamped to the durations below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float SpeedCmS = 0.f;
	/** The shortest flight, however near the planet is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float MinDurationS = 0.f;
	/** The longest flight, however far the planet is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float MaxDurationS = 0.f;
	/** Height of the flight path's arc as a share of the flight distance; 0 flies straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin="0"))
	float CurveHeightRatio = 0.f;

	/** clamp(DistanceCm / SpeedCmS, MinDurationS, MaxDurationS); a speed of 0 counts as instant. */
	float GetFlightDurationS(double DistanceCm) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
