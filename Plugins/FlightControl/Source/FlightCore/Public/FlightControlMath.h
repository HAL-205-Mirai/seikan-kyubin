#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightDriftState.h"
#include "FlightInput.h"

/**
 * The flight input shaping, its rules and the translation law. No UObjects: safe to call from the physics thread. The
 * shaping and the rotation law are pure; the drift functions (UpdateDrift, NextVelocityMs, LinearAccelWorld) step
 * FFlightDriftState in place.
 */
namespace FlightControlMath
{
	/**
	 * Sticks through FlightCoreMath::ShapeAxis, the throttle through the trigger deadzone, the pitch inverted by
	 * bInvertPitch; the afterburner only with the trigger pulled and never with the handbrake held; the handbrake passes
	 * through; the level-off with the button or a centred pitch. Steering never waits for the trigger.
	 */
	FLIGHTCORE_API FFlightCommand ShapeInput(const FFlightRawInput& Raw, const FFlightBodyParams& P, const FFlightControlParams& C);

	/** The speed cap (the velocity's length), m/s: TopSpeed, times AfterburnerMultiplier (floored at MinAfterburnerMultiplier) with the afterburner. */
	FLIGHTCORE_API double SpeedLimit(bool bAfterburner, const FFlightControlParams& C);

	/**
	 * The drift step (design 4.1 with 13.2), stepped in place on the physics thread: whether the ship is drifting and
	 * how hard the released handbrake's charge becomes a boost — which only a held-to-released edge, over the charge
	 * threshold, with the trigger pulled, above DriftMinSpeed, and not cancelled, can grant. Counts each bDrifting
	 * change in DriftTransitions; every release clears the charge. Dt <= 0 or a non-finite Dt changes nothing.
	 */
	FLIGHTCORE_API void UpdateDrift(FFlightDriftState& S, const FVector& VelocityMs, const FVector& Nose, const FFlightCommand& Cmd, bool bHandbrakeCancelled, const FFlightControlParams& C, float Dt);

	/**
	 * The drift translation law (design 4.2 with 15.5), velocity in m/s in, the next step's velocity out. A backward
	 * velocity (V . Nose < 0) without the handbrake splits: the backward part brakes to a stop and the sideways part
	 * turns onto the nose at the align gain; no thrust, no boost. Otherwise the thrust adds speed along the nose (along
	 * the velocity with the handbrake) until the cap (DriftMaxSpeed with the handbrake, TopSpeed times the afterburner
	 * without), the handbrake steers the path by the stick, the grip turns the velocity onto the nose without losing
	 * speed, and a live boost scales the speed toward DriftBoostSpeed while the slip is at most 90 deg. A speed hold
	 * (Cmd.bSpeedHold) replaces the thrust, the deceleration and the cap with the speed moving toward max(SpeedHoldMs, 0)
	 * by at most max(SpeedHoldRateMs2, 0) x Dt, the velocity's direction kept (the nose's at rest), and skips the live
	 * boost; the handbrake's steering, the grip and the handbrake's backward clamp still run. A backward split with a
	 * hold below the speed is rescaled to end at max(the hold, the speed - the rate x Dt). Dt <= 0 returns the input
	 * velocity.
	 */
	FLIGHTCORE_API FVector NextVelocityMs(FFlightDriftState& S, const FVector& VelocityMs, const FVector& Nose, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt);

	/**
	 * The drift translation law, cm/s^2: steps the drift state and flies one physics step's velocity through
	 * NextVelocityMs, answering with the acceleration that carries the velocity there within Dt. Dt <=
	 * UE_KINDA_SMALL_NUMBER or a non-finite Dt answers 0 and leaves the state alone.
	 */
	FLIGHTCORE_API FVector LinearAccelWorld(FFlightDriftState& S, const FQuat& ControlWorld, const FVector& VelocityCmS, const FFlightCommand& Cmd, bool bHandbrakeCancelled, const FFlightControlParams& C, float Dt);

	/**
	 * TargetAngVelWorld (rad/s) with the part that raises the nose's world pitch slowed to a stop at MaxPitch, and pulled
	 * back past it, looking ahead by the current pitch rate over ControlInterpSpeed. Only rotation about the level right
	 * axis changes the world pitch, so a pull in a steep bank (a flat turn) is not held back.
	 */
	FLIGHTCORE_API FVector LimitPitch(const FQuat& ControlWorld, const FVector& AngVelWorld, const FVector& TargetAngVelWorld, const FFlightControlParams& C);

	/**
	 * Commanded world angular velocity, rad/s: Turn x TurnRate (times DriftTurnMultiplier with the handbrake) about
	 * world up, Pitch x PitchRate (or the level-off) about the level right axis, the wings rolled back to level, through
	 * LimitPitch. The rates do not depend on speed.
	 */
	FLIGHTCORE_API FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C);

	/** The rotation law: world angular acceleration (rad/s^2), through the rate controller with its own gain and cap, plus the swing the nose's heading turn gives the frame the rates are held in. */
	FLIGHTCORE_API FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C);
}
