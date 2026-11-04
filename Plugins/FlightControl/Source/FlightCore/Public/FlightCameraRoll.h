#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"

/**
 * The camera's roll with a flat turn: eases toward the world yaw rate's share of TurnRate, times CameraRollMax, dead
 * inside CameraRollDeadzone. + is right side down, as the model's VisualRollDeg. Plain C++, no UObjects.
 */
struct FLIGHTCORE_API FFlightCameraRoll
{
	/** Camera roll, deg: + = the camera's right side down (turning right). */
	float RollDeg = 0.f;

	/** Back to level at once (respawning, ResetTo). */
	void Reset();

	/**
	 * Eases toward CameraRollMax scaled by the yaw rate's share of TurnRate, clamped to [0, FlightCoreLimits::MaxCameraRoll]
	 * and 0 inside CameraRollDeadzone or without a TurnRate to divide by. The easing is 1 - exp(-CameraRollInterpSpeed x Dt)
	 * per step and lands on the target at once at InterpSpeed 0; Dt <= 0 changes nothing.
	 */
	void Update(float YawRateDeg, float Dt, const FFlightControlParams& C);
};
