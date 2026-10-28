#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/FlightParamLimits.h"
#include "JetControlParams.generated.h"

/**
 * Every tunable value of the Jet control mode (FCS_Jet keys, Battlefield 6-style energy model on the
 * ship's rigid body), authored in SI units (m, s, deg). Plain data only, so the physics thread can copy
 * it safely. Values shared with the Outer Wilds mode (gravity, deadzones, contact) stay in FShipFlightParams.
 */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FJetControlParams
{
	GENERATED_BODY()

	/** Level-flight speed at full throttle, m/s; throttle t settles level flight at t times this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "1"))
	float LevelTopSpeed = 120.f;

	/** Thrust at full throttle without afterburner, m/s^2. Drag is derived so full throttle levels off at LevelTopSpeed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float MaxThrustAccel = 19.6f;

	/** The afterburner multiplies the throttle's level-flight speed by this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "1"))
	float AfterburnerMultiplier = 1.8f;

	/** Throttle change per second at full throttle input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float ThrottleChangeRate = 0.5f;

	/** How hard lift pulls the velocity onto the nose: acceleration per m/s of sideslip, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift", meta = (ClampMin = "0"))
	float AlignGain = 8.f;

	/** Optimal turning (corner) speed, m/s: pitch and yaw rates peak here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "1"))
	float CornerSpeed = 94.f;

	/** Floor of the speed-dependent turn factor, so the nose can always be pointed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0", ClampMax = "1"))
	float MinTurnFactor = 0.25f;

	/** Peak pitch rate at the corner speed, deg/s. Also sets the lift limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float PitchRate = 65.f;

	/** Reverses the pitch input (stick and keys together): pushing forward raises the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn")
	bool bInvertPitch = false;

	/** Peak yaw rate at the corner speed, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float YawRate = 40.f;

	/** Roll rate, deg/s; independent of speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float RollRate = 140.f;

	/** Rate controller gain, 1/s: FCS_Jet's first-order rate lag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float ControlInterpSpeed = 5.f;

	/** Cap on the controller's angular acceleration per axis, deg/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float MaxAngularAccel = 720.f;

	/** Auto-level: commanded rate per degree of pitch or roll, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float AutoLevelGain = 2.5f;

	/** Spring arm length, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLength = 14.f;

	/** Camera height above the arm end, m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float CameraHeight = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLagSpeed = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraRotationLagSpeed = 12.f;

	/** Spring arm collision probe. Off, as in FCS_Jet: with it on the view jitters against the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraCollisionTest = false;

	/** Horizontal field of view, deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float BaseFOV = 90.f;

	/** Extra field of view while the afterburner is lit, deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float AfterburnerFOVBonus = 14.f;

	/** How fast the field of view eases toward its target, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float FOVInterpSpeed = 4.f;

	/** Free look: degrees per unit of mouse delta, at the player's 1x. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float FreeLookSensitivity = 6.6f;

	/** Free look: right stick rate at full deflection, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float FreeLookStickRate = 140.f;

	/** How fast the view recentres after free look is released, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float FreeLookReturnSpeed = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "180"))
	float FreeLookYawLimit = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "89"))
	float FreeLookPitchLimit = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bInvertFreeLookPitch = false;

	/** Shaped right stick deflection that counts as looking around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float StickLookEngageThreshold = 0.05f;
};
