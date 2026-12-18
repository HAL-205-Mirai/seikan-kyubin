#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightInputDevice.h"
#include "FlightTelemetry.generated.h"

/** Read-only flight state shown by the HUD and read by tests. */
USTRUCT(BlueprintType)
struct FLIGHTCORE_API FFlightTelemetry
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

	/** The nose's world yaw, deg: 0 = world +X, 90 = world +Y, turning right is positive, range [0, 360). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float HeadingDeg = 0.f;

	/** Body rates in deg/s: X = roll right, Y = pitch up, Z = yaw right. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FVector RatesDeg = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bLanded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bAutoLevel = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float LastImpactMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bHasImpact = false;

	/** Trigger pull after the trigger deadzone, 0..1 (the thrust button gives 1). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float Throttle = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bAfterburner = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bFreeLook = false;

	/**
	 * Free-look offset, deg: X = yaw right, Y = pitch up. In the free orbit (both limits at 180) it is the view's turn
	 * read as a yaw and a pitch, any roll left out, so past the top it reads the other way round (yaw 180): for display
	 * only.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FVector2D FreeLookOffset = FVector2D::ZeroVector;

	/** The pitch rate at full stick, deg/s (PitchRate; independent of speed). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float MaxPitchRateDeg = 0.f;

	/** The model's roll, deg: + = right wing down. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float VisualRollDeg = 0.f;

	/** The model's pitch, deg: + = nose up. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float VisualPitchDeg = 0.f;

	/** The handbrake is held (after the input blocks took theirs away). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bHandbrake = false;

	/** The ship is in the drift mode: the handbrake is held and a side is picked. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bDrifting = false;

	/** The side the ship drifts to, -1 to 1: + = right, passing 0 while the sides switch. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float DriftSlide = 0.f;

	/** The drift charge fraction, 0-1: ChargeSeconds / (3 x DriftSecondsPerLevel). */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float DriftCharge = 0.f;

	/** The velocity's angle against the nose, deg; 0 under 0.1 m/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float SlipDeg = 0.f;

	/** The release boost's seconds left, s. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float BoostRemaining = 0.f;

	/** The running release boost's charge, 0-1. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float BoostPower = 0.f;

	/**
	 * The turn's camera roll, deg: + = the camera's right side down (turning right) looking forward. With the free look
	 * turned the camera banks by it times FlightLookMath::CameraRollShare: not at all looking straight across, the other
	 * way looking back.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float CameraRollDeg = 0.f;

	/** The input device the player used last. */
	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	EFlightInputDevice ActiveDevice = EFlightInputDevice::KeyboardMouse;
};

/** Telemetry values measured from the ship's body. */
namespace FlightTelemetry
{
	FLIGHTCORE_API void SplitVelocity(const FVector& VelocityCmS, float& OutSpeedMs, float& OutHSpeedMs, float& OutVSpeedMs);

	/** Hull-bottom altitude in m from a downward trace distance measured at the actor origin. */
	FLIGHTCORE_API float AltitudeFromTrace(float TraceDistanceCm, const FFlightBodyParams& P);

	/**
	 * The nose's world yaw in deg: 0 = world +X, 90 = world +Y, turning right is positive, range [0, 360).
	 * A nearly vertical nose (its flat length squared <= 1e-4, for a unit Forward) keeps PreviousHeadingDeg. A Forward with
	 * a NaN or infinite component gives 0 (FVector::ContainsNaN catches both). A heading that comes out as -0, or that
	 * rounds up to 360 in float, is returned as 0, so a display never prints "-0" or "nan".
	 */
	FLIGHTCORE_API float HeadingDeg(const FVector& Forward, float PreviousHeadingDeg);
}
