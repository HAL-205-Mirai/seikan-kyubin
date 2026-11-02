#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightInput.h"

/**
 * The flight input shaping, its rules and the translation law. Pure functions, no UObjects: safe to call from
 * the physics thread.
 */
namespace FlightControlMath
{
	/**
	 * Sticks through FlightCoreMath::ShapeAxis, the throttle through the trigger deadzone, the pitch inverted by
	 * bInvertPitch; the afterburner only with the trigger pulled and never with the handbrake held; the handbrake passes
	 * through; the level-off with the button or a centred pitch. Steering never waits for the trigger.
	 */
	FLIGHTCORE_API FFlightCommand ShapeInput(const FFlightRawInput& Raw, const FFlightBodyParams& P, const FFlightControlParams& C);

	/** Most forward speed, m/s: TopSpeed, times AfterburnerMultiplier (floored at MinAfterburnerMultiplier) with the afterburner. */
	FLIGHTCORE_API double SpeedLimit(bool bAfterburner, const FFlightControlParams& C);

	/** Acceleration along the nose, m/s^2, for a forward speed in m/s; never carries the speed past its target within Dt. */
	FLIGHTCORE_API double ForwardAccel(double ForwardSpeedMs, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt);

	/**
	 * The translation law, cm/s^2: ForwardAccel along the nose and the sideslip pulled back; no gravity.
	 * The sideways pull works like a lift alignment, but no lift cap bounds it.
	 */
	FLIGHTCORE_API FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt);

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
