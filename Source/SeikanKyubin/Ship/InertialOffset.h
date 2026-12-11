#pragma once

#include "CoreMinimal.h"

/**
 * A point hung on a damped spring from a moving anchor. The point keeps its own velocity when the anchor's velocity
 * changes, so it falls behind an anchor that speeds up, swings to the outside of a turn and passes its place a little
 * before it settles. It reads the anchor's velocity, never its location: a frame that moves the anchor by an extra
 * whole physics step does not move the point.
 */
struct FInertialOffset
{
	/** One frame; returns the point's offset from the anchor in world space, at most MaxCm long. */
	FVector Step(const FVector& AnchorVelocity, const float FrequencyHz, const float DampingRatio, const float MaxCm,
		const float DeltaSeconds)
	{
		if (!LastAnchorVelocity || FrequencyHz <= 0.f)
		{
			LastAnchorVelocity = AnchorVelocity;
			Offset = FVector::ZeroVector;
			OffsetVelocity = FVector::ZeroVector;
			return Offset;
		}
		OffsetVelocity -= AnchorVelocity - *LastAnchorVelocity;
		LastAnchorVelocity = AnchorVelocity;

		// Semi-implicit Euler is stable only while the angular frequency times the step stays well under 2.
		const double Omega = UE_TWO_PI * FrequencyHz;
		const int32 Substeps = FMath::Max(1, FMath::CeilToInt(DeltaSeconds / MaxSubstepS));
		const double SubstepS = DeltaSeconds / Substeps;
		for (int32 Substep = 0; Substep < Substeps; ++Substep)
		{
			OffsetVelocity += (-Omega * Omega * Offset - 2.0 * DampingRatio * Omega * OffsetVelocity) * SubstepS;
			Offset += OffsetVelocity * SubstepS;
			StopAtMax(MaxCm);
		}
		return Offset;
	}

	/** Unset until the first step. */
	TOptional<FVector> LastAnchorVelocity;
	FVector Offset = FVector::ZeroVector;
	FVector OffsetVelocity = FVector::ZeroVector;

private:
	static constexpr double MaxSubstepS = 1.0 / 120.0;

	/** At the limit the point drops its outward velocity, so it leaves the limit as soon as the spring pulls it back. */
	void StopAtMax(const float MaxCm)
	{
		if (Offset.SizeSquared() <= FMath::Square(double(MaxCm)))
		{
			return;
		}
		const FVector Outward = Offset.GetSafeNormal();
		Offset = Outward * MaxCm;
		OffsetVelocity -= Outward * FMath::Max(0.0, OffsetVelocity | Outward);
	}
};
