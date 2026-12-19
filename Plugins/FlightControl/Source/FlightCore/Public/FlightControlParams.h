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

	/** Thrust at full trigger pull, m/s^2; the pull scales it linearly. Along the nose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Acceleration = 20.f;

	/** Deceleration once the trigger is released, and while over the top speed, m/s^2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "0"))
	float Deceleration = 20.f;

	/** Cap on the speed (the velocity's length), m/s; the afterburner multiplies it. With the handbrake held DriftHoldSpeed and DriftMaxSpeed set the speed instead. */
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

	/** Seconds of drift (drift mode on, grip held) per charge level; three levels, the release boost's power is level / 3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0.05"))
	float DriftSecondsPerLevel = 1.f;

	/** The drift mode starts only above this speed, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftMinSpeed = 16.f;

	/** Speed with the drift button alone, without throttle, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftHoldSpeed = 60.f;

	/** Speed with the drift button and full throttle, m/s; the afterburner does not raise it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftMaxSpeed = 80.f;

	/** Angle the slide holds between the nose and the path, deg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "5", ClampMax = "60"))
	float DriftAngleDeg = 35.f;

	/** Turn rate of the path in a drift with the stick centred, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftArcRateNeutral = 35.f;

	/** Turn rate of the path in a drift with the stick fully toward the drift, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftArcRateTight = 60.f;

	/** Turn rate of the path in a drift with the stick half way against the drift, deg/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftArcRateWide = 15.f;

	/** Time the slide takes to swing from one side to the other, s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0.1"))
	float DriftSwitchSeconds = 0.7f;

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
	 * centre by the turn rate / this, and it returns to the centre once the turn ends. 0 = the view is always on the ship
	 * apart from the drift slide (CameraDriftSlideLagSec). With CameraLookAheadSec above 0, must be above 0 and sets how
	 * fast aiming eases the offset back to centre.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0"))
	float CameraLookLagSpeed = 0.f;

	/** Chase camera: the view direction's damping ratio, 0-1: like CameraPositionDamping, at CameraLookLagSpeed. 0 = a plain exponential lag, no overshoot. Ignored while CameraLookAheadSec is above 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraLookDamping = 0.f;

	/** Chase camera: the furthest the view may trail the ship, deg, so the ship stays near the centre however hard it turns. Also caps the look-ahead angle. 0 = the view is always on the ship apart from the drift slide (CameraDriftSlideLagSec). */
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

	/** Chase camera: look ahead directly along the smoothed heading turn rate, seconds (no look spring); 0 disables it. */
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

	/**
	 * Chase camera: look ahead by the slower of the nose's and the velocity's turn rates (velocity at least 2 m/s), so a
	 * drift's slide building or ending does not swing the view. Overrides bCameraLookAheadFromVelocity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bCameraLookAheadSlowerHeading = false;

	/**
	 * Chase camera: in a healthy drift, the camera trails the ship's sideways speed by this many seconds without turning
	 * to it, so the ship slides out across a steady background (the spring arm's world lag shows a drift that way). The
	 * speed is capped at the drift's top speed (DriftMaxSpeed), so a faster drift shows at most that slide, and grip
	 * loss or a broken slide stops it. It eases in and out at CameraLagSpeed. 0 = off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "0.2"))
	float CameraDriftSlideLagSec = 0.f;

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

	/** The player's setting, not a tuning value (so not a UPROPERTY): multiplies FFlightBodyParams::StickExponent for pitch and turn only. */
	float SteerExponentScale = 1.f;
};
