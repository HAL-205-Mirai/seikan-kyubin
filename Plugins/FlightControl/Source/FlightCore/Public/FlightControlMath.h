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
	 * bInvertPitch; the afterburner only with the trigger pulled; the level-off with the button or a centred pitch.
	 * Steering never waits for the trigger.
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
}
