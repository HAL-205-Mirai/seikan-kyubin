#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/Control/ShipFlightParams.h"
#include "ShipTelemetry.generated.h"

/** Read-only flight state shown by the HUD and read by tests. */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FShipTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float SpeedMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float HSpeedMs = 0.f;

	/** Up = +. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float VSpeedMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float AltitudeM = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bHasGround = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float PitchDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float RollDeg = 0.f;

	/** Body rates in deg/s: X = roll right, Y = pitch up, Z = yaw right. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FVector RatesDeg = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bLanded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bAutoLevel = false;

	/** The Outer Wilds brake is held. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bBraking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bGravityOn = true;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float LastImpactMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bHasImpact = false;

	/** Applied (shaped) thrust in [-1, 1]: X = forward, Y = right, Z = up. While braking, the brake's thrust on the same scale. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FVector ThrustInput = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	EShipControlMode Mode = EShipControlMode::OuterWilds;

	/** Jet throttle setting, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float Throttle = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bAfterburner = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bFreeLook = false;

	/** Free-look offset, deg: X = yaw right, Y = pitch up. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FVector2D FreeLookOffset = FVector2D::ZeroVector;

	/** Jet mode's current max pitch rate, deg/s (depends on speed). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float MaxPitchRateDeg = 0.f;
};

/** Telemetry values measured from the ship's body. */
namespace ShipTelemetry
{
	FCS_OUTERWILDS_API void SplitVelocity(const FVector& VelocityCmS, float& OutSpeedMs, float& OutHSpeedMs, float& OutVSpeedMs);

	/** Hull-bottom altitude in m from a downward trace distance measured at the actor origin. */
	FCS_OUTERWILDS_API float AltitudeFromTrace(float TraceDistanceCm, const FShipFlightParams& P);
}
