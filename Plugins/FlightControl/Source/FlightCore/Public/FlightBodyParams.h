#pragma once

#include "CoreMinimal.h"
#include "FlightCoreLimits.h"
#include "FlightBodyParams.generated.h"

/**
 * The ship's tunables the flight code shares: the mesh frame, input shaping, the camera probe and contact.
 * Authored in SI units (m, s, deg); code converts to Unreal units (cm) at the boundary. Plain data only, so the
 * physics thread can copy it safely.
 */
USTRUCT(BlueprintType)
struct FLIGHTCORE_API FFlightBodyParams
{
	GENERATED_BODY()

	/** Yaw from the control frame (+X forward) to the mesh frame: 0 for a model whose nose is +X, 90 for one whose nose is +Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame")
	float MeshYawOffsetDeg = 0.f;

	/** Radial stick deadzone, fraction of full deflection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0", ClampMax = "0.95"))
	float StickDeadzone = 0.15f;

	/** Stick response curve exponent (1 = linear). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0.1"))
	float StickExponent = 1.5f;

	/** Trigger deadzone, fraction of full pull. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0", ClampMax = "0.95"))
	float TriggerDeadzone = 0.05f;

	/** Spring arm collision probe radius, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraProbeRadius = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float Friction = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0", ClampMax = "1"))
	float Restitution = 0.2f;

	/** A hit within this many seconds counts as contact. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float ContactWindow = 0.25f;

	/** Altitude at or below which the ship counts as in contact, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float ContactAltitude = 0.25f;

	/** Max linear speed for LANDED, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float LandedMaxSpeed = 0.5f;

	/** Max angular speed for LANDED, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float LandedMaxAngularSpeed = 5.f;

	/** How long the landed conditions must hold, s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float LandedHoldTime = 0.5f;

	/** Impacts slower than this are treated as resting contact, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float MinImpactSpeed = 0.3f;

	/** LAST IMPACT turns yellow at this speed, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float ImpactWarnSpeed = 3.f;

	/** LAST IMPACT turns red at this speed, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float ImpactDangerSpeed = 8.f;

	/** Actor origin to the hull bottom, m; the altitude is measured from the hull bottom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float GroundClearance = 0.f;

	/** Downward trace length for ALT, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float AltitudeTraceRange = 10000.f;
};
