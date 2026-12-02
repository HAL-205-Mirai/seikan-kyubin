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

	/** The cargo's travel alpha at ElapsedRealS after it starts: 0 to 1 over CargoTravelDurationS, then 1. */
	SEIKANKYUBIN_API float CargoTravelAlpha(const USpinHandoverMotion& Motion, float ElapsedRealS);
}
