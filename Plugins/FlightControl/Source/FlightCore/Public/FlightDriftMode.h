#pragma once

#include "CoreMinimal.h"

struct FFlightControlParams;
struct FFlightDriftState;

/** The drift mode's pure rules: when it is entered and flipped, how the slide sweeps, how fast the path turns. */
namespace FlightDriftMode
{
	/** A centred stick under this (absolute turn) does not enter the drift mode. */
	inline constexpr float EnterTurnThreshold = 0.1f;

	/** Turn against the drift direction past this flips it. */
	inline constexpr float FlipTurnThreshold = 0.5f;

	/**
	 * The drift direction after this step: 0 = out, +1 = right, -1 = left. From 0 it enters with the sign of Turn when
	 * |Turn| >= EnterTurnThreshold and SpeedMs is above MinSpeedMs. Running, it flips when Turn x Direction is below
	 * -FlipTurnThreshold and is kept otherwise, whatever the speed.
	 */
	FLIGHTCORE_API int32 DirectionAfter(int32 Direction, float Turn, double SpeedMs, float MinSpeedMs);

	/**
	 * The path's signed turn rate, deg/s, + = right: the arc rate for the stick against the drift (neutral, tight toward
	 * it, wide half way against it) times the slide. 0 with Direction 0; a negative tuning rate reads as 0.
	 */
	FLIGHTCORE_API double ArcRateDeg(const FFlightDriftState& State, float Turn, const FFlightControlParams& Control);

	/**
	 * The drift's side while the drift is healthy: State.Direction (+1 right, -1 left) when Direction is not 0, the
	 * grip is held and the slide is not broken, else 0. Grip loss is excluded on purpose: a contact's bounce must not
	 * show as a slide. The chase camera's drift slide is gated on it.
	 */
	FLIGHTCORE_API int32 HealthyDriftSide(const FFlightDriftState& State);

	/**
	 * The path's turn rate once the slide has fully formed, deg/s, + = right: the arc rate for the stick against the
	 * drift (neutral, tight toward it, wide half way against it), signed by Direction. 0 outside a healthy drift (see
	 * HealthyDriftSide): no direction, lost grip or a broken slide (recovering); a negative tuning rate reads as 0.
	 */
	FLIGHTCORE_API double TargetArcRateDeg(const FFlightDriftState& State, float Turn, const FFlightControlParams& Control);

	/**
	 * Moves the slide to Direction with a limited acceleration and brakes in time to stop on it, without passing +-1.
	 * The acceleration swings the slide in DriftSwitchSeconds and stays under the nose's angular acceleration limit.
	 * Dt <= 0 or not finite changes nothing; Direction 0 zeroes the slide, its rate and its acceleration at once. The
	 * step's acceleration lands in SlideAccel, within that bound, on the landing step too.
	 */
	FLIGHTCORE_API void AdvanceSlide(FFlightDriftState& State, const FFlightControlParams& Control, float Dt);

	/**
	 * The horizontal angle from the velocity's heading to the nose's heading, deg, -180 to 180, + = the nose is right of
	 * the path. 0 when either has no horizontal heading.
	 */
	FLIGHTCORE_API double SignedSlipDeg(const FVector& Velocity, const FVector& Nose);

	/** The slip the slide commands less the slip measured, deg, -180 to 180 (SignedSlipDeg is 0 without a heading). */
	FLIGHTCORE_API double SlipErrorDeg(const FFlightDriftState& State, const FVector& Velocity, const FVector& Nose, const FFlightControlParams& Control);

	/**
	 * The unit direction the velocity takes this step in the drift mode, in heading and elevation. Under lost grip it
	 * keeps its direction and sets bSlideBroken. Otherwise its heading turns by ArcRateDeg x Dt (and, while bSlideBroken,
	 * also closes SlipErrorDeg by 1 - e^(-AlignGain x Dt), clearing bSlideBroken once the error is under 5 deg) and its
	 * elevation closes on the nose's by the same share. With no horizontal velocity the heading is the nose's less
	 * Slide x DriftAngleDeg and the elevation the nose's.
	 */
	FLIGHTCORE_API FVector NextPathDirection(FFlightDriftState& State, const FVector& Velocity, const FVector& Nose, float Turn, const FFlightControlParams& Control, float Dt);

	/**
	 * The nose's yaw rate target about world up, deg/s, for the rate controller (gain ControlInterpSpeed): its output is
	 * the yaw acceleration 10 x (the wanted rate - YawRateDeg) + SlideAccel x DriftAngleDeg, deg/s^2. The wanted rate
	 * is ArcRateDeg + SlideRate x DriftAngleDeg + 6 x SlipErrorDeg; the error and the feed-forward drop out while
	 * bSlideBroken, and the error with no horizontal velocity. With ControlInterpSpeed about 0 the target is the wanted rate.
	 */
	FLIGHTCORE_API double NoseYawTargetDeg(const FFlightDriftState& State, float Turn, const FVector& Velocity, const FVector& Nose, double YawRateDeg, const FFlightControlParams& Control);
}
