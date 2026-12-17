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

	/** The speed the held drift button moves the ship to, m/s: DriftHoldSpeed with no throttle to DriftMaxSpeed with full throttle, each floored at 0. */
	FLIGHTCORE_API double DriftSpeedMs(float Thrust, const FFlightControlParams& C);

	/**
	 * The drift step, stepped in place on the physics thread: the drift mode's side and slide while the handbrake is
	 * held (FlightDriftMode::DirectionAfter, AdvanceSlide), its charge (runs in the drift mode while the grip holds),
	 * and how hard the released handbrake's charge becomes a boost — which only a held-to-released edge, at level 1 or
	 * more, not cancelled, can grant; the throttle and the speed do not matter. Counts each bDrifting change in
	 * DriftTransitions (a side switch is none); every release clears the charge and the mode. Dt <= 0 or a non-finite
	 * Dt changes nothing.
	 */
	FLIGHTCORE_API void UpdateDrift(FFlightDriftState& S, const FVector& VelocityMs, const FFlightCommand& Cmd, bool bHandbrakeCancelled, const FFlightControlParams& C, float Dt);

	/**
	 * The translation law, velocity in m/s in, the next step's velocity out. In the drift mode (S.Direction != 0) the
	 * speed moves to DriftSpeedMs (up at Acceleration, down at Deceleration) and the direction by
	 * FlightDriftMode::NextPathDirection. Otherwise a backward velocity (V . Nose < 0) splits: the backward part brakes
	 * to a stop and the sideways part turns onto the nose at the align gain; no thrust, no boost. Otherwise the thrust
	 * adds speed along the nose until the cap (TopSpeed times the afterburner), or, with the handbrake held, the speed
	 * moves to DriftSpeedMs the same way; the grip turns the velocity onto the nose without losing speed, and a live
	 * boost scales the speed toward DriftBoostSpeed while the slip is at most 90 deg. A speed hold (Cmd.bSpeedHold)
	 * replaces the thrust, the deceleration and the cap (or the drift speed) with the speed moving toward
	 * max(SpeedHoldMs, 0) by at most max(SpeedHoldRateMs2, 0) x Dt, the velocity's direction kept (the nose's at rest),
	 * and skips the live boost; the grip still runs outside the drift mode. A backward split with a hold below the
	 * speed is rescaled to end at max(the hold, the speed - the rate x Dt). Dt <= 0 returns the input velocity.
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
	 * Commanded world angular velocity, rad/s: Turn x TurnRate about world up outside the drift mode (with the handbrake
	 * too), or in it the yaw rate FlightDriftMode::NoseYawTargetDeg gives, Pitch x PitchRate (or the level-off) about
	 * the level right axis, the wings rolled back to level, through LimitPitch. Drift is the state the translation law
	 * has just stepped, OwnVelocityMs the velocity it flew (the body's without its carries), m/s.
	 */
	FLIGHTCORE_API FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C, const FFlightDriftState& Drift, const FVector& OwnVelocityMs);

	/** The rotation law: world angular acceleration (rad/s^2), through the rate controller with its own gain and cap, plus the swing the nose's heading turn gives the frame the rates are held in. */
	FLIGHTCORE_API FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C, const FFlightDriftState& Drift, const FVector& OwnVelocityMs);
}
