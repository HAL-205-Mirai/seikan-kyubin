#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"

/**
 * The free look's state: how far the view is turned from centre, as a rotation in the camera's frame for it (X forward,
 * Y right, Z up). With both limits at 180 (FlightLookMath::IsFreeOrbit) the rotation itself is the state and the view
 * orbits freely. Otherwise the state is the two turntable angles in Offset, each held at its limit (or wrapped at a
 * limit of 180), and the rotation is built from them. Plain C++.
 */
struct FLIGHTCORE_API FFlightFreeLook
{
	/**
	 * The view's turn from centre, in the camera's frame for it: the chase camera's lagged boom
	 * (FFlightChaseCamera::FreeLookTurn), or the ship's own frame on the spring arm. Exactly identity when centred.
	 */
	FQuat Rotation = FQuat::Identity;

	/** Yaw (X, right) and pitch (Y, up), deg: the state under the limits; in the free orbit read back from Rotation for display. */
	FVector2D Offset = FVector2D::ZeroVector;

	/**
	 * The stick's rate, deg/s, which the return to centre carries on from: X yaw and Y pitch under the limits; in the
	 * free orbit how fast the rotation vector of Rotation changes. The mouse adds nothing to it.
	 */
	FVector RateDegS = FVector::ZeroVector;

	/** The mode the state was last updated in (FlightLookMath::IsFreeOrbit): a change carries the view across. */
	bool bOrbit = false;
};

/**
 * The free look: the mouse and the right stick turn the view, which comes back to centre once let go. Pure functions,
 * no UObjects: safe to call from the physics thread.
 */
namespace FlightLookMath
{
	/** True once the (shaped) right stick is deflected past StickLookEngageThreshold. */
	FLIGHTCORE_API bool IsStickLooking(const FVector2D& Stick, const FFlightControlParams& C);

	/** True when both free look limits are 180 (or more): the view then orbits freely, over the top too. */
	FLIGHTCORE_API bool IsFreeOrbit(const FFlightControlParams& C);

	/**
	 * One frame of the free look.
	 *
	 * While looking, the mouse (FreeLookSensitivity deg a unit) and the stick (FreeLookStickRate deg/s) turn the view:
	 * - in the free orbit (IsFreeOrbit), about the view's own up and right, so the picture always moves the way the
	 *   input pushes, upside down and straight over the ship too;
	 * - otherwise as a turntable: yaw and pitch, each held at its limit, or wrapped within -180 to 180 at a limit of 180.
	 *
	 * Once let go, it comes back to centre on a critically damped spring at FreeLookReturnSpeed, starting from the
	 * stick's own rate: a held view and a mouse start softly, a stick's swing carries on before it turns back, and a
	 * stick crossing its dead zone does not jerk. It comes back the shorter way and lands exactly on centre.
	 *
	 * A limit changed while flying can switch the mode: the view then keeps where it looks, and the turntable stands it
	 * upright.
	 */
	FLIGHTCORE_API void UpdateFreeLook(FFlightFreeLook& Look, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FFlightControlParams& C);

	/** Spring-arm relative rotation: the free look's rotation on top of the arm's MeshYawOffsetDeg yaw. */
	FLIGHTCORE_API FRotator ArmRotation(const FQuat& FreeLook, float MeshYawOffsetDeg);

	/**
	 * How much of the turn's camera roll a free-looked view shows, -1 to 1: the share of the ship's roll axis (its nose)
	 * along the view. 1 centred, 0 looking straight across, up or down, -1 looking back. The camera can only roll about
	 * the way it looks, so this banks the picture with the ship from any side, upside down too.
	 */
	FLIGHTCORE_API double CameraRollShare(const FQuat& FreeLook);

	/**
	 * Field of view after one frame, easing toward OverrideFOV when one is given, otherwise toward BaseFOV
	 * (+ AfterburnerFOVBonus while the afterburner is lit). Either target is clamped to the camera limits.
	 */
	FLIGHTCORE_API float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FFlightControlParams& C, TOptional<float> OverrideFOV = TOptional<float>());
}
