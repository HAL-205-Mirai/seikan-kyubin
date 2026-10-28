#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/FlightParamLimits.h"
#include "DriveControlParams.generated.h"

/**
 * Tunables of the Drive control mode: left stick drives and turns flat, right stick / mouse aims the nose, the
 * wings stay level. Authored in SI units (m, s, deg). The energy model (thrust, drag, lift, afterburner), the rate
 * controller and the camera are the Jet mode's (FJetControlParams); the stick and mouse shaping are the shared
 * FShipFlightParams values. Plain data only, so the physics thread can copy it safely.
 */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FDriveControlParams
{
	GENERATED_BODY()

	/** Flat-turn rate about world up at full left-stick deflection, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float TurnRate = 60.f;

	/** Nose yaw rate about world up at full right-stick deflection, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim", meta = (ClampMin = "0"))
	float AimYawRate = 90.f;

	/** Nose pitch rate at full right-stick deflection, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim", meta = (ClampMin = "0"))
	float AimPitchRate = 70.f;

	/** Reverses the aim's up/down: stick up / mouse up then lowers the nose. The player's Drive Invert Y flips this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim")
	bool bInvertPitch = false;

	/** Pitch limit, deg: the nose slows to a stop here, so the ship never goes past vertical and flips over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim", meta = (ClampMin = "0", ClampMax = "85"))
	float MaxPitch = 80.f;

	/** Holds the wings level and slows the pitch near MaxPitch: commanded rate per degree, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aim", meta = (ClampMin = "0"))
	float LevelGain = 2.5f;

	/**
	 * Extra thrust along the nose at full left-stick forward or back, m/s^2 (back brakes, then reverses). Pulling back
	 * also cuts the engine's thrust in proportion, so the back stick slows the ship whatever the throttle.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float StickThrustAccel = 10.f;

	/** Backward speed, m/s, at which pulling back stops adding reverse thrust, so reversing stays slow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "1"))
	float MaxReverseSpeed = 10.f;
};
