#pragma once

#include "CoreMinimal.h"

namespace CargoShotPath
{
	/** A cubic Bezier from a gate to a planet. */
	struct SEIKANKYUBIN_API FPath
	{
		FVector P0 = FVector::ZeroVector;
		FVector P1 = FVector::ZeroVector;
		FVector P2 = FVector::ZeroVector;
		FVector P3 = FVector::ZeroVector;

		FVector LocationAt(double Alpha) const;

		/** Unit tangent; the chord's direction, else world forward, where the curve has no tangent. */
		FVector DirectionAt(double Alpha) const;
	};

	/**
	 * Leaves Start along StartDirection for LaunchStraightRatio of the distance to Target, and arcs up along world Z by
	 * CurveHeightRatio of that distance near two thirds of the way. With both ratios 0 the path is the linear lerp.
	 */
	SEIKANKYUBIN_API FPath Make(const FVector& Start, const FVector& StartDirection, const FVector& Target,
		float LaunchStraightRatio, float CurveHeightRatio);

	/**
	 * The share of the path covered at TimeShare in [0, 1]: s*t + (1 - s)*t^k with s = StartSpeedShare in [0, 1] and
	 * k = EaseExponent >= 1. It starts at s times the average speed, speeds up, and ends at 1; k = 1 is t itself.
	 */
	SEIKANKYUBIN_API double LaunchProgress(double TimeShare, double StartSpeedShare, double EaseExponent);
}
