#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"

/**
 * The prototype's chase camera (FFlightControlParams::bChaseCamera). The camera's own position follows a boom point
 * ArmLength behind and CameraHeight above the ship, in the ship's level frame (the nose's yaw and pitch, no roll)
 * turned by the free look, with an exponential lag at CameraLagSpeed; it always looks at the ship with the horizon
 * level (the ship's camera roll banks it on top), and the view tilts up by CameraSpeedTiltDeg with the speed's share of
 * the afterburner's top speed. The lag is per step, so its distances depend a little on the frame rate. Plain C++,
 * no UObjects: lengths in cm (world units), speeds in m/s, angles in degrees.
 */
struct FLIGHTCORE_API FFlightChaseCamera
{
	/** The camera's world location, cm. */
	FVector LocationCm = FVector::ZeroVector;

	/** The view's upward tilt, deg. */
	float TiltDeg = 0.f;

	/** False until the first update, which snaps. */
	bool bStarted = false;

	/** The shake's clock, s: it runs with the updates, so the shake holds still while the game is paused. */
	double ShakeSeconds = 0.0;

	/** The next update snaps: the location onto its boom point and the tilt onto its target. */
	void Reset();

	/**
	 * Moves the camera one step and returns its world rotation: the look from LocationCm at the ship, then the tilt.
	 * The first update, bSnap and a CameraLagSpeed of 0 put the location on the boom point at once; otherwise it moves
	 * 1 - e^(-CameraLagSpeed x Dt) of the way there. The tilt eases the same way at CameraTiltInterpSpeed toward
	 * CameraSpeedTiltDeg (clamped to [0, FlightCoreLimits::MaxCameraSpeedTilt]) times SpeedRatio, and snaps with the
	 * location. Dt <= 0 moves nothing but the first update or a snap.
	 */
	FQuat Update(const FVector& ShipCm, const FVector& Nose, const FVector2D& FreeLookDeg, double SpeedMs, float Dt,
		bool bSnap, const FFlightControlParams& C);

	/** The boom's rotation: the nose's yaw and pitch with no roll, plus the free look's yaw (X) and pitch (Y), the pitch kept within +-89 deg. */
	static FRotator BoomRotation(const FVector& Nose, const FVector2D& FreeLookDeg);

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

	/** The FOV the chase camera eases toward: the override, else BaseFOV plus AfterburnerFOVBonus x SpeedRatio, clamped to 10-170. */
	static float TargetFOV(double SpeedMs, const FFlightControlParams& C, const TOptional<float>& OverrideFOV);

	/** One FOV step toward TargetFOV, 1 - e^(-FOVInterpSpeed x Dt) of the way (at once at FOVInterpSpeed 0); Dt <= 0 holds. */
	static float UpdateFOV(float CurrentFOV, double SpeedMs, float Dt, const FFlightControlParams& C, const TOptional<float>& OverrideFOV);
};
