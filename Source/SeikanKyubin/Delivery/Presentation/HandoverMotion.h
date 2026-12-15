#pragma once

#include "CoreMinimal.h"

class USpinHandoverMotion;

namespace HandoverMotion
{
	/** Below this length of the cross product of the unit up and target directions, the target lies straight above or below. */
	inline constexpr double MinSpinAxisLength = 0.01;

	/** The axis of the spin and the signed spin angle, deg, at which the cargo moves. */
	struct FSpinPlan
	{
		/** Unit; a positive rotation about it turns the model's up toward the target. */
		FVector Axis = FVector::ForwardVector;
		/** Where the up faces the target, less ReleaseLeadDeg, not below -WindUpDeg: reached on the forward swing. */
		float TriggerAngleDeg = 0.f;
	};

	/**
	 * Spins about normalize(Up x TargetDirection), so the axis is normal to Up; FallbackAxis when the target lies straight
	 * above or below. The up faces the target at the angle between Up and TargetDirection, in [0, 180]. Any one frame.
	 */
	SEIKANKYUBIN_API FSpinPlan PlanSpin(const FVector& Up, const FVector& TargetDirection, const FVector& FallbackAxis, const USpinHandoverMotion& Motion);

	/**
	 * The signed spin angle at ElapsedRealS: 0 to -WindUpDeg over WindUpDurationS through WindUpEaseFunc, then -WindUpDeg to
	 * 360 over SpinDurationS through SpinEaseFunc, then 360. No wind-up while WindUpDeg or WindUpDurationS is 0.
	 */
	SEIKANKYUBIN_API float SpinAngleDeg(const USpinHandoverMotion& Motion, float ElapsedRealS);

	/** The real time at which the forward swing first reaches AngleDeg: the wind-up's end for an angle <= -WindUpDeg, the motion's end for >= 360. */
	SEIKANKYUBIN_API float SpinTimeAtAngleS(const USpinHandoverMotion& Motion, float AngleDeg);

	/**
	 * The real time from the spin's start at which the cargo starts its travel: the trigger for a cargo that leaves the ship;
	 * CargoTravelDurationS before the trigger, not below 0, for a cargo that comes from the surface.
	 */
	SEIKANKYUBIN_API float CargoTravelStartS(const USpinHandoverMotion& Motion, const FSpinPlan& Plan);

	/** The cargo's travel alpha at ElapsedRealS after it starts: 0 to 1 over CargoTravelDurationS, then 1. */
	SEIKANKYUBIN_API float CargoTravelAlpha(const USpinHandoverMotion& Motion, float ElapsedRealS);

	/** The hull rim SinceAccentS after its accent: StrengthAtAccent on the accent, falling linearly to 0 over FadeS; 0 before the accent. */
	SEIKANKYUBIN_API float HullRimAfterAccent(float StrengthAtAccent, float FadeS, float SinceAccentS);

	/** The signed spin angle at which the forward swing starts: -WindUpDeg, or 0 without a wind-up. */
	SEIKANKYUBIN_API float SwingStartAngleDeg(const USpinHandoverMotion& Motion);

	/**
	 * Of ModelPoints (from the spin's centre), the one farthest from the line along SpinAxis: the point that draws the
	 * widest circle in the spin. Returns its part normal to the axis, whose length is that circle's radius; the first of
	 * equals, and zero when every point lies on the axis.
	 */
	SEIKANKYUBIN_API FVector FarSideFromSpinAxis(const FVector& SpinAxis, TConstArrayView<FVector> ModelPoints);

	/**
	 * The world rotation of the spin ring: its Z axis is the plane's normal (SpinAxis) and its X axis is InPlaneReference, both
	 * unit and turned the same way. The plane turns about normal x view toward DirectionToViewer (a unit vector) until
	 * |normal . view| reaches MinFacing, and not at all when it already faces the viewer that much; a normal on either side
	 * of the plane counts alike.
	 */
	SEIKANKYUBIN_API FQuat RingRotation(const FVector& SpinAxis, const FVector& InPlaneReference, const FVector& DirectionToViewer, float MinFacing);
}
