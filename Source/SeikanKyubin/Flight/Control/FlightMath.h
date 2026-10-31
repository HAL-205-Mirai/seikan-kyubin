#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipFlightParams.h"

/**
 * Flight math every control mode shares: input shaping, the control frame, pilot rates, the rate controller
 * and rotation integration. Pure functions, no UObjects: safe to call from the physics thread.
 */
namespace FlightMath
{
	inline constexpr float CmPerMeter = 100.f;

	/** Radial deadzone, rescale to [0, 1], response curve, clamp to the unit circle. */
	SEIKANKYUBIN_API FVector2D ShapeStick(const FVector2D& Raw, float Deadzone, float Exponent);

	/** Axial deadzone and curve on one stick axis, sign preserved, clamped to [-1, 1]. */
	SEIKANKYUBIN_API float ShapeAxis(float Raw, float Deadzone, float Exponent);

	/** Deadzone and rescale of a 0..1 trigger. */
	SEIKANKYUBIN_API float ShapeTrigger(float Raw, float Deadzone);

	/** Mouse delta to a virtual stick value in [-1, 1] per axis (no deadzone). */
	SEIKANKYUBIN_API FVector2D MouseToStick(const FVector2D& MouseDelta, float Sensitivity);

	/** Per axis, the input with the larger magnitude wins. */
	SEIKANKYUBIN_API FVector2D CombineLook(const FVector2D& Stick, const FVector2D& Mouse);

	/** Rotation taking control-frame vectors (X forward, Y right, Z up) into mesh-local vectors. */
	SEIKANKYUBIN_API FQuat MeshFromControl(const FShipFlightParams& P);

	/** World rotation of the control frame for a body whose mesh has world rotation MeshWorld. */
	SEIKANKYUBIN_API FQuat ControlToWorld(const FQuat& MeshWorld, const FShipFlightParams& P);

	/** Gravity acceleration in world space, m/s^2 (zero when bGravity is false). */
	SEIKANKYUBIN_API FVector GravityAccel(bool bGravity, const FShipFlightParams& P);

	/** Pitch (nose up = +) and roll (right wing down = +) of the control frame relative to the horizon, deg. */
	SEIKANKYUBIN_API void PitchRollDeg(const FQuat& ControlWorld, float& OutPitchDeg, float& OutRollDeg);

	/**
	 * "Pilot rates" are body rates in deg/s with X = roll right, Y = pitch up, Z = yaw right.
	 * These convert them to/from a control-frame angular velocity in rad/s (right-hand rule
	 * about X forward, Y right, Z up), which is how the physics engine integrates rotation.
	 */
	SEIKANKYUBIN_API FVector PilotRatesToAngVel(const FVector& PilotRatesDeg);
	SEIKANKYUBIN_API FVector AngVelToPilotRates(const FVector& AngVelRad);

	/** Per-axis P controller on pilot rates with a gain (1/s) and a cap (deg/s^2); returns deg/s^2. */
	SEIKANKYUBIN_API FVector RateControl(const FVector& CurrentPilotRates, const FVector& TargetPilotRates, float Gain, float MaxAccel);

	/** Torque giving AlphaWorld (rad/s^2) for principal inertia PrincipalInertia whose axes have world rotation InertiaWorld. */
	SEIKANKYUBIN_API FVector TorqueForAngularAccel(const FQuat& InertiaWorld, const FVector& PrincipalInertia, const FVector& AlphaWorld);

	/** Integrates an orientation by a world angular velocity (rad/s) over Dt seconds. */
	SEIKANKYUBIN_API FQuat IntegrateRotation(const FQuat& Rotation, const FVector& AngVelWorld, float Dt);
}
