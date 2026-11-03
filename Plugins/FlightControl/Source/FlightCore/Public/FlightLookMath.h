#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"

/**
 * The free look: the mouse and the right stick turn the view, which eases back to centre. Pure functions,
 * no UObjects: safe to call from the physics thread.
 */
namespace FlightLookMath
{
	/** True once the (shaped) right stick is deflected past StickLookEngageThreshold. */
	FLIGHTCORE_API bool IsStickLooking(const FVector2D& Stick, const FFlightControlParams& C);

	/** Free-look offset (deg; X = yaw right, Y = pitch up) after one frame, or eased back to centre when not looking. */
	FLIGHTCORE_API FVector2D UpdateFreeLook(const FVector2D& Offset, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FFlightControlParams& C);

	/** Spring-arm relative rotation: the free-look offset on top of the arm's MeshYawOffsetDeg yaw. */
	FLIGHTCORE_API FRotator ArmRotation(const FVector2D& FreeLookOffset, float MeshYawOffsetDeg);

	/**
	 * Field of view after one frame, easing toward OverrideFOV when one is given, otherwise toward BaseFOV
	 * (+ AfterburnerFOVBonus while the afterburner is lit). Either target is clamped to the camera limits.
	 */
	FLIGHTCORE_API float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FFlightControlParams& C, TOptional<float> OverrideFOV = TOptional<float>());
}
