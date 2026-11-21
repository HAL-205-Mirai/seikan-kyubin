#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"

/**
 * The chase camera (FFlightControlParams::bChaseCamera), with optional speed-keyed framing, a framing hold and
 * ship-frame following. The camera's own position follows a boom point
 * ArmLength behind and CameraHeight above the ship, in the ship's level frame (the nose's yaw and pitch, no roll), with
 * an exponential lag at CameraLagSpeed, or with inertia at a CameraPositionDamping above 0; it looks at the ship with
 * the horizon level (the ship's camera roll banks it on top), trailing a turn when CameraLookLagSpeed and
 * CameraLookMaxOffsetDeg are set, and the view tilts up by CameraSpeedTiltDeg with the speed's share of the
 * afterburner's top speed. The free look then turns that whole camera about the ship (FreeLookTurn): at once, on its
 * sphere, over the top too. The plain lag is per step, so its distances depend a little on the frame rate.
 * Plain C++, no UObjects: lengths in cm (world units), speeds in m/s, angles in degrees.
 */
struct FLIGHTCORE_API FFlightChaseCamera
{
	/** Owner-set before each update, like bInertiaBlocked; captures the hold on the first effective update after it turns on. */
	bool bFramingHeld = false;
	/** True after the first framing sample; Reset clears it. */
	bool bFramingStarted = false;
	/** Speed read by the framing curve, frozen while held, m/s; the arm passes it to UpdateFOV while the curve is on. */
	double FramingSpeedMs = 0.0;
	/** Horizontal length of the captured offset in the boom frame, m; the held target uses the full offset. */
	float HeldArmM = 0.f;
	/** Ship position at the last committed boom sample, cm. */
	FVector PreviousShipCm = FVector::ZeroVector;
	/** Owner-set ship velocity in cm/s, used by look-ahead. */
	FVector ShipVelocityCmS = FVector::ZeroVector;
	/** Smoothed heading turn axis times angular speed, rad/s. */
	FVector LeadRate = FVector::ZeroVector;
	/** Heading and its source at the last committed step. */
	FVector PreviousHeading = FVector::ForwardVector;
	bool bPreviousHeadingFromVelocity = false;
	/** The look spring's last committed target. */
	FVector PreviousLookTarget = FVector::ForwardVector;

	/** Interpolate the speed-keyed arm length (m) and FOV (deg). */
	static void FramingAt(double SpeedMs, const FFlightControlParams& C, float& OutArmM, float& OutFOVDeg);

	/** The camera's world location before the free look, cm: the lag follows the ship's own motion here. */
	FVector LocationCm = FVector::ZeroVector;

	/** Where the camera is, cm: LocationCm turned about the ship by the free look. */
	FVector CameraLocationCm = FVector::ZeroVector;

	/** The camera's own velocity, cm/s; relative to the ship in ship-frame mode. */
	FVector VelocityCmS = FVector::ZeroVector;

	/** The boom point at the last step, cm: the spring's target moves from here to the new one over a step. */
	FVector PreviousBoomPointCm = FVector::ZeroVector;

	/**
	 * A unit vector that trails the ship with CameraLookLagSpeed: the direction the view looks before the tilt, or with
	 * bCameraLookLeads its mirror across the line to the ship.
	 */
	FVector LookDirection = FVector::ForwardVector;

	/** How fast LookDirection moves, 1/s. */
	FVector LookVelocity = FVector::ZeroVector;

	/** The direction from the camera to the ship at the last step: a unit vector. */
	FVector PreviousToShip = FVector::ForwardVector;

	/** The view's upward tilt, deg. */
	float TiltDeg = 0.f;

	/** False until the first update, which snaps. */
	bool bStarted = false;

	/** The shake's clock, s: it runs with the updates, so the shake holds still while the game is paused. */
	double ShakeSeconds = 0.0;

	/**
	 * No inertia while true; the owner sets it before each update (AFlightShipPawn::BlockCameraInertia). The location
	 * follows with the plain lag whatever CameraPositionDamping, and the view's offset from the ship eases away (see
	 * LookOffsetScale). Clearing it brings both back.
	 */
	bool bInertiaBlocked = false;

	/**
	 * The share of CameraLookMaxOffsetDeg the view may be off the ship, 0-1. It eases toward 0 while bInertiaBlocked, else
	 * toward 1, by 1 - e^(-CameraLookLagSpeed x Dt) a step, so the view comes back to the ship without a jump; a snap sets
	 * it at once.
	 */
	double LookOffsetScale = 1.0;

	/** The next update snaps: the location onto its boom point and the tilt onto its target. */
	void Reset();

	/**
	 * Moves the camera one step and returns its world rotation: the look from LocationCm toward the ship, then the tilt,
	 * all turned about the ship by FreeLookTurn, which also takes LocationCm to CameraLocationCm. FreeLook is the free
	 * look's rotation (FFlightFreeLook::Rotation), in the frame of the lagged boom the view sees: the view's own heading,
	 * and its pitch less the camera's look down at the ship (from its actual offset in the boom frame), so the frame
	 * is level flying level and pitched with the ship climbing or diving; the boom's own frame when the view is straight
	 * up or down. The lag and the look below follow the ship's own boom and never see the free look.
	 * The first update, bSnap and a CameraLagSpeed of 0 put the location on the boom point at once. Otherwise, at a
	 * CameraPositionDamping of 0 (or with bInertiaBlocked) it moves 1 - e^(-CameraLagSpeed x Dt) of the way there; above 0
	 * it follows on a spring and a damper, settling the same speed / CameraLagSpeed behind whatever the frame rate.
	 * LookDirection follows the ship the same way at CameraLookLagSpeed and CameraLookDamping, never further off than
	 * CameraLookMaxOffsetDeg x LookOffsetScale; it stays on the ship when CameraLookLagSpeed or CameraLookMaxOffsetDeg is
	 * 0. With CameraLookAheadSec > 0, the heading's turn rate (velocity above 2 m/s when enabled, else nose) eases at
	 * the build or release rate, rotating the look target ahead by rate times seconds, capped at CameraLookMaxOffsetDeg.
	 * Each update whose heading source differs from the last reseeds the history and eases the rate toward zero at the
	 * release rate; a single switch then rebuilds from the new source. Snaps clear the rate.
	 * Otherwise bCameraLookLeads mirrors the view.
	 * The tilt eases at CameraTiltInterpSpeed toward CameraBaseTiltDeg plus CameraSpeedTiltDeg times SpeedRatio, clamped
	 * to the tilt limit.
	 * With the framing curve enabled, the boom and height scale with speed. A hold freezes the framing speed and
	 * captures the actual offset in the boom frame; while held the spring follows it in the ship frame in every mode.
	 * Its direction eases back to the boom line at CameraLagSpeed while keeping the captured length. In world-follow
	 * mode this raises the camera to the boom's angle while held.
	 * Ship-frame following removes translation from the spring's target. A snap does all of them at once, with no velocity left over. Dt <= 0 moves
	 * nothing but the first update or a snap.
	 */
	FQuat Update(const FVector& ShipCm, const FVector& Nose, const FQuat& FreeLook, double SpeedMs, float Dt,
		bool bSnap, const FFlightControlParams& C);

	/** The boom's rotation: the nose's yaw and pitch with no roll, the pitch kept within +-89 deg. */
	static FRotator BoomRotation(const FVector& Nose);

	/**
	 * The rotation the free look adds about the ship: FreeLook, given in Frame (X along it, Z its up; a yaw and a pitch,
	 * no roll), turned into the world, and exactly none when FreeLook is identity. From centre a yaw turns the camera
	 * about the frame's up and a pitch about its right, which is level, so a view that looks along the frame keeps its
	 * horizon level under a pitch: the way the free look turns the spring arm in the ship's frame.
	 */
	static FQuat FreeLookTurn(const FRotator& Frame, const FQuat& FreeLook);

	/** The boom point, cm: ArmLength back along the boom and CameraHeight up its own up axis from the ship. */
	static FVector BoomPoint(const FVector& ShipCm, const FRotator& Boom, const FFlightControlParams& C);

	/** The speed's share of the afterburner's top speed, 0-1; 0 when that top speed is 0. */
	static double SpeedRatio(double SpeedMs, const FFlightControlParams& C);

	/** How far the speed is from TopSpeed to the afterburner's top speed, 0-1; 0 when the afterburner adds nothing. */
	static double BurnRatio(double SpeedMs, const FFlightControlParams& C);

	/**
	 * The shake at Seconds on the shake's clock, cm, in the view's frame (Y right, Z up, X always 0): the slow sines at
	 * CameraShakeAmplitude x SpeedRatio plus the fast sines at CameraBurnShakeAmplitude x BurnRatio. It is added to what
	 * the camera shows only, never to LocationCm, so the lag stays smooth and the rotation stays on the ship.
	 */
	static FVector ShakeOffsetCm(double Seconds, double SpeedMs, const FFlightControlParams& C);

	/** The override, else the curve's FOV when enabled, else BaseFOV plus AfterburnerFOVBonus x SpeedRatio, clamped to 10-170. */
	static float TargetFOV(double SpeedMs, const FFlightControlParams& C, const TOptional<float>& OverrideFOV);

	/** One FOV step toward TargetFOV, 1 - e^(-FOVInterpSpeed x Dt) of the way (at once at FOVInterpSpeed 0); Dt <= 0 holds. */
	static float UpdateFOV(float CurrentFOV, double SpeedMs, float Dt, const FFlightControlParams& C, const TOptional<float>& OverrideFOV);

private:
	/** Held offset in the previous boom frame: its direction eases to the boom line at CameraLagSpeed, keeping its captured length. */
	FVector HeldOffsetLocal = FVector::ZeroVector;
	FQuat PreviousBoomRotation = FQuat::Identity;
	/** Hold state at the last effective framing update. */
	bool bPreviousFramingHeld = false;
	/** Follow mode at the last committed boom and ship sample. */
	bool bPreviousFollowInShipFrame = false;
	/** One spring step of LookDirection toward Target, limited around ToShip, the unit direction from camera to ship. */
	void UpdateLook(const FVector& ToShip, const FVector& Target, float Dt, bool bSnapNow, const FFlightControlParams& C);
};
