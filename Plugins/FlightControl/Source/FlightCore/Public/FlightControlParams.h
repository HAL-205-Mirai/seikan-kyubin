#pragma once

#include "CoreMinimal.h"
#include "FlightCoreLimits.h"
#include "FlightControlParams.generated.h"

/**
 * Every flight-control tunable: speed, flat turn and pitch, the visual model tilt, the drift and the camera and free
 * look. Ported from the Jet4 prototype (af98902); the wings stay level and the model tilt is visual only.
 */
USTRUCT(BlueprintType)
struct FLIGHTCORE_API FFlightControlParams
{
	GENERATED_BODY()

	/** Thrust at full trigger pull, m/s^2; the pull scales it linearly. Along the nose; along the velocity with the handbrake held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Acceleration = 20.f;

	/** Deceleration once the trigger is released, and while over the top speed, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Deceleration = 20.f;

	/** Cap on the speed (the velocity's length), m/s; the afterburner multiplies it. With the handbrake held DriftMaxSpeed caps instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float TopSpeed = 120.f;

	/** The afterburner multiplies the top speed by this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "1"))
	float AfterburnerMultiplier = 1.8f;

	/** How fast the velocity's direction turns onto the nose without losing speed: each step closes 1 - e^(-AlignGain x Dt) of the angle, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float AlignGain = 8.f;

	/** Seconds without grip after a hull impact, s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float ContactGripLossSeconds = 0.35f;

	/** Yaw rate multiplier with the handbrake held: 60 x 1.5 = 90 deg/s at the defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftTurnMultiplier = 1.5f;

	/** Rate the velocity's heading swings toward the nose with the handbrake at full turn, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftSteerRate = 40.f;

	/** Grip that turns the velocity back onto the nose while the handbrake is held, 1/s (0 = the drift keeps its slip). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftAlignGain = 0.f;

	/** How fast the release boost charges while drifting and thrusting, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftChargeRate = 1.f;

	/** Drifting needs more than this; a release boosts only above it, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftMinSpeed = 16.f;

	/** Speed cap with the handbrake held; the afterburner does not raise it, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftMaxSpeed = 80.f;

	/** Sideslip angle at which the held handbrake counts as a drift, deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0", ClampMax = "90"))
	float DriftMinSlip = 10.f;

	/** Least charge a released handbrake grants its boost from, 0-1; a release still needs a charge above 0, so 0 grants none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0", ClampMax = "1"))
	float DriftBoostMinCharge = 0.15f;

	/** How long a release boost runs, s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftBoostSeconds = 0.6f;

	/** Release boost: speed gained per second at full boost power, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftBoostAccel = 360.f;

	/** Speed cap during a release boost, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftBoostSpeed = 240.f;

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
	 * Auto-level: commanded rate per degree, 1/s; also how fast knocked wings come back to level (0 leaves a
	 * knocked ship banked).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float AutoLevelGain = 2.5f;

	/** Pitch limit, deg: the nose slows to a stop here, so the ship never goes past vertical and flips over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0", ClampMax = "85"))
	float MaxPitch = 70.f;

	/** Slows the nose to a stop near MaxPitch (and pulls it back past it): commanded pitch rate per degree, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turn", meta = (ClampMin = "0"))
	float PitchLimitGain = 2.5f;

	/** Model roll at full left-stick turn, deg: the visible ship banks, the body does not. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0", ClampMax = "90"))
	float MaxVisualRoll = 60.f;

	/** Extra model pitch at full left-stick pitch, deg, on top of the body's own pitch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0", ClampMax = "45"))
	float MaxVisualPitch = 20.f;

	/** How fast the model's roll and pitch follow the stick, 1/s (0 = at once). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (ClampMin = "0"))
	float VisualTiltSpeed = 8.f;

	/** The camera's distance behind the ship, m: the spring arm's length, or the chase camera's boom. With bCameraFramingCurve on, this is the rest key. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLength = 14.f;

	/** Camera height above the arm end (the chase camera's boom end), m. With bCameraFramingCurve on, this is the rest key and scales with the boom at every speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float CameraHeight = 2.5f;

	/** How fast the camera catches up, 1/s: the spring arm's lagged origin, or the chase camera's own position (1 - e^(-speed x Dt) per step; 0 = no lag). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLagSpeed = 10.f;

	/** How fast the spring arm's rotation catches up, 1/s; the chase camera has CameraLookLagSpeed instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraRotationLagSpeed = 12.f;

	/**
	 * The prototype's chase camera in place of the spring arm. The camera's own position follows a boom point ArmLength
	 * behind and CameraHeight above the ship, in its level frame (the nose's yaw and pitch, no roll; the free look turns
	 * the boom), lagging at CameraLagSpeed, and it always looks at the ship with the horizon level (the camera roll still
	 * banks it in turns). The view tilts up by CameraSpeedTiltDeg and the FOV widens by AfterburnerFOVBonus, both with
	 * the speed's share of the afterburner's top speed. With bCameraFramingCurve on, FOV follows the curve instead of AfterburnerFOVBonus. It reads the tuning, not the spring arm's own properties: no
	 * collision probe, no CameraRotationLagSpeed, no TargetOffset. Off: the spring arm, and the FOV widens with the lit
	 * afterburner.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bChaseCamera = false;

	/**
	 * Chase camera: the position's damping ratio, 0-1. Above 0 the camera has its own velocity on a spring and a damper:
	 * it still settles speed / CameraLagSpeed behind, but it starts and stops with inertia and overshoots a little, the
	 * more the lower this is. 0 = the plain exponential lag.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraPositionDamping = 0.f;

	/**
	 * Chase camera: how fast the view's direction follows the ship, 1/s: while the view turns, the ship leads the view's
	 * centre by the turn rate / this, and it returns to the centre once the turn ends. 0 = the view is always on the ship; look-ahead requires a value above 0.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLookLagSpeed = 0.f;

	/** Chase camera: the view direction's damping ratio, 0-1: like CameraPositionDamping, at CameraLookLagSpeed. 0 = a plain exponential lag, no overshoot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraLookDamping = 0.f;

	/** Chase camera: the furthest the view may trail the ship, deg, so the ship stays near the centre however hard it turns. Also caps the look-ahead angle. 0 = the view is always on the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "45"))
	float CameraLookMaxOffsetDeg = 0.f;

	/**
	 * Chase camera: with CameraLookLagSpeed, the view runs ahead of a turn by the same amount instead of trailing it, so
	 * the ship swings to the outside of the turn, as if its inertia carried it on, and comes back once the turn ends.
	 * Off: the view trails and the ship leads into the turn. Ignored while CameraLookAheadSec is above 0.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraLookLeads = false;

	/** Chase camera: the view's upward tilt at the afterburner's top speed, deg; the ship sits that much below the centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "30"))
	float CameraSpeedTiltDeg = 2.f;

	/** Chase camera: how fast the tilt eases toward its target, 1/s (0 = at once). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraTiltInterpSpeed = 6.f;

	/** Chase camera: upward tilt at rest, deg; adds to CameraSpeedTiltDeg, with the sum capped at 30 deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "30"))
	float CameraBaseTiltDeg = 0.f;

	/** Chase camera: use speed-keyed boom and FOV, starting at ArmLength and BaseFOV at rest; ignores AfterburnerFOVBonus. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraFramingCurve = false;

	/** Chase camera: boom length at TopSpeed, m; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLengthCruise = 14.f;

	/** Chase camera: boom length at the afterburner's top speed, m; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLengthBurn = 14.f;

	/** Chase camera: boom length at CameraFramingGateSpeedMs, m; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float ArmLengthGate = 14.f;

	/** Chase camera: field of view at TopSpeed, deg; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float FOVCruise = 90.f;

	/** Chase camera: field of view at the afterburner's top speed, deg; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float FOVBurn = 90.f;

	/** Chase camera: field of view at CameraFramingGateSpeedMs, deg; used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float FOVGate = 90.f;

	/** Chase camera: speed of the last framing key, m/s; raised to the afterburner's top speed if lower. Used only when bCameraFramingCurve is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraFramingGateSpeedMs = 432.f;

	/** Chase camera: spring the camera relative to the ship, removing translation from the lag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraFollowInShipFrame = false;

	/** Chase camera: look ahead along the heading's turn rate, seconds; 0 disables it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLookAheadSec = 0.f;

	/** Chase camera: look-ahead rate ease while building, 1/s; 0 is immediate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLookAheadBuildRate = 3.f;

	/** Chase camera: look-ahead rate ease while releasing, 1/s; 0 is immediate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLookAheadReleaseRate = 10.f;

	/** Chase camera: use velocity heading when moving at least 2 m/s, otherwise the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraLookAheadFromVelocity = true;

	/** Chase camera: the slow shake along the view's right and up at the afterburner's top speed, m, scaled by the speed's share of it. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraShakeAmplitude = 0.f;

	/** Chase camera: the fast buzz along the view's right and up at the afterburner's top speed, m, scaled by how far the speed is from TopSpeed to there. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraBurnShakeAmplitude = 0.f;

	/** Spring arm collision probe. Off, as in the Jet prototype: with it on the view jitters against the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraCollisionTest = false;

	/** Horizontal field of view, deg. With bCameraFramingCurve on, this is the rest key. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "10", ClampMax = "170"))
	float BaseFOV = 90.f;

	/** Extra field of view, deg (ignored by the chase camera framing curve): while the afterburner is lit, or with the chase camera at the afterburner's top speed (scaled by the speed's share of it). */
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

	/**
	 * How fast the view comes back to centre once the free look is let go, 1/s (0 = at once).
	 * It starts softly unless the stick was still turning, and settles in about 6.6 / this many seconds.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float FreeLookReturnSpeed = 8.f;

	/** Free look: how far the view may turn left or right from centre, deg; 180 = no limit. With both limits at 180 the view orbits freely, over the top too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "180"))
	float FreeLookYawLimit = 170.f;

	/** Free look: how far the view may tilt up or down from centre, deg; 180 = no limit. With both limits at 180 the view orbits freely, over the top too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "180"))
	float FreeLookPitchLimit = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bInvertFreeLookPitch = false;

	/** Shaped right stick deflection that counts as looking around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float StickLookEngageThreshold = 0.05f;

	/** Camera roll at a full TurnRate yaw, deg: + = right side down, like the model's VisualRollDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "45"))
	float CameraRollMax = 15.f;

	/** Deadzone on the yaw rate's share of TurnRate under which the camera does not roll, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraRollDeadzone = 0.1f;

	/** How fast the camera roll eases toward its target, 1/s (0 = at once). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraRollInterpSpeed = 3.f;
};
