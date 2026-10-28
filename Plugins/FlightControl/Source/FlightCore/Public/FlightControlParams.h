#pragma once

#include "CoreMinimal.h"
#include "FlightCoreLimits.h"
#include "FlightControlParams.generated.h"

/**
 * Every flight-control tunable: speed, flat turn and pitch, the visual model tilt, camera and free look. Ported
 * from FCS_TestDemo's Jet4 (af98902); the wings stay level and the model tilt is visual only.
 */
USTRUCT(BlueprintType)
struct FLIGHTCORE_API FFlightControlParams
{
	GENERATED_BODY()

	/** Thrust along the nose at full trigger pull, m/s^2; the pull scales it linearly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Acceleration = 20.f;

	/** Deceleration once the trigger is released, and while over the top speed, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Deceleration = 20.f;

	/** Cap on the speed along the nose, m/s; the afterburner multiplies it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float TopSpeed = 120.f;

	/** The afterburner multiplies the top speed by this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "1"))
	float AfterburnerMultiplier = 1.8f;

	/** How hard the velocity is pulled back onto the nose: acceleration per m/s of sideways speed, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float AlignGain = 8.f;

	/** Horizontal turn rate at full left-stick turn, deg/s; independent of speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float TurnRate = 60.f;

	/** Pitch rate at full left-stick pitch, deg/s; independent of speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float PitchRate = 65.f;

	/** Reverses the pitch input (stick and keys together): pushing forward raises the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn")
	bool bInvertPitch = false;

	/** Rate controller gain, 1/s: how fast the rates follow their targets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float ControlInterpSpeed = 5.f;

	/** Cap on the controller's angular acceleration per axis, deg/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float MaxAngularAccel = 720.f;

	/**
	 * Auto-level: commanded rate per degree, 1/s; in Jet4 also how fast knocked wings come back to level (0
	 * leaves a knocked ship banked).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float AutoLevelGain = 2.5f;

	/** Pitch limit, deg: the nose slows to a stop here, so the ship never goes past vertical and flips over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0", ClampMax = "85"))
	float MaxPitch = 80.f;

	/** Slows the nose to a stop near MaxPitch (and pulls it back past it): commanded pitch rate per degree, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float PitchLimitGain = 2.5f;

	/** Model roll at full left-stick turn, deg: the visible ship banks, the body does not. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0", ClampMax = "90"))
	float MaxVisualRoll = 70.f;

	/** Extra model pitch at full left-stick pitch, deg, on top of the body's own pitch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0", ClampMax = "45"))
	float MaxVisualPitch = 20.f;

	/** How fast the model's roll and pitch follow the stick, 1/s (0 = at once). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0"))
	float VisualTiltSpeed = 8.f;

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

	/** Free look: right stick rate at full deflection, deg/s; the requirement's view rotation speed. */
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
