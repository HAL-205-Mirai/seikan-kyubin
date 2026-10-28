#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/FlightParamLimits.h"
#include "ShipFlightParams.generated.h"

/**
 * The ship's tunables that every control mode shares (frame, gravity, input shaping, camera, contact, readout,
 * gauge) plus the Outer Wilds mode's own thrust and rotation. Authored in SI units (m, s, deg); code converts
 * to Unreal units (cm) at the boundary. Plain data only, so the physics thread can copy it safely.
 */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FShipFlightParams
{
	GENERATED_BODY()

	/** Yaw from the control frame (+X forward) to the mesh frame. The TIE mesh nose is +Y, hence +90. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame")
	float MeshYawOffsetDeg = 90.f;

	/** Forward thrust, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float ForwardAccel = 20.f;

	/** Backward thrust, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float BackAccel = 20.f;

	/** Left/right thrust, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float LateralAccel = 20.f;

	/** Up thrust, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float UpAccel = 20.f;

	/** Down thrust, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float DownAccel = 20.f;

	/** Constant gravity along world -Z, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thrust", meta = (ClampMin = "0"))
	float Gravity = 9.8f;

	/** Brake (held): the most its thrusters push against the velocity, m/s^2; stronger than the manual ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake", meta = (ClampMin = "0"))
	float BrakeAccel = 40.f;

	/** Brake: deceleration per unit of speed below BrakeAccel, 1/s, so the last metres per second fade over about 1 / this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake", meta = (ClampMin = "0"))
	float BrakeGain = 4.f;

	/** Pitch rate at full stick, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float MaxPitchRate = 60.f;

	/** Yaw rate at full stick, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float MaxYawRate = 60.f;

	/** Roll rate while a roll button is held, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float RollRate = 90.f;

	/** Rate controller gain: angular acceleration per unit of rate error, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float RateGain = 8.f;

	/** Cap on the controller's angular acceleration per axis, deg/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float MaxAngularAccel = 180.f;

	/** Auto-level gain: commanded rate per unit of tilt, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation", meta = (ClampMin = "0"))
	float LevelGain = 2.f;

	/** When true, stick up pitches the nose down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	bool bInvertPitch = false;

	/** Radial stick deadzone, fraction of full deflection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0", ClampMax = "0.95"))
	float StickDeadzone = 0.15f;

	/** Stick response curve exponent (1 = linear). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0.1"))
	float StickExponent = 1.5f;

	/** Trigger deadzone, fraction of full pull. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0", ClampMax = "0.95"))
	float TriggerDeadzone = 0.05f;

	/** Virtual stick deflection per unit of mouse delta, at the player's 1x (the Outer Wilds look and the Drive aim). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input", meta = (ClampMin = "0"))
	float MouseSensitivity = 0.15f;

	/** Spring arm length, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLength = 18.f;

	/** Camera height above the arm end, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float CameraHeight = 4.f;

	/** Horizontal field of view, deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float CameraFOV = 90.f;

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

	/** Distance from the actor origin to the hull bottom when level, m (the TIE's half-height). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float GroundClearance = 2.985f;

	/** Downward trace length for ALT, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact", meta = (ClampMin = "0"))
	float AltitudeTraceRange = 10000.f;

	/** Show the flight readout (engine on-screen debug messages; not drawn in Shipping builds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readout")
	bool bShowReadout = true;

	/** Show the miniature six-cube thrust gauge fixed in the lower-left of the camera view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge")
	bool bShowMiniGauge = true;

	/** Distance of the gauge in front of the camera, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge", meta = (ClampMin = "0.2"))
	float MiniGaugeDistance = 1.f;

	/** Gauge centre as a fraction of the half view width (left) and half view height (down). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge", meta = (ClampMin = "0", ClampMax = "1"))
	FVector2D MiniGaugeScreen = FVector2D(0.78, 0.62);

	/** Tilt of the gauge so all six cubes are visible (forward and back would otherwise face the lens). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge")
	FRotator MiniGaugeRotation = FRotator(20.0, 35.0, 0.0);

	/** Distance from the gauge centre to each cube's inner face, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge", meta = (ClampMin = "0"))
	float MiniCoreRadius = 0.03f;

	/** Mini cube edge length, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge", meta = (ClampMin = "0.001"))
	float MiniCubeSize = 0.015f;

	/** Extra mini cube length at full thrust, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mini Gauge", meta = (ClampMin = "0"))
	float MiniMaxStretch = 0.08f;
};
