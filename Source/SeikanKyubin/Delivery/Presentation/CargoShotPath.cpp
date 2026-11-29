#include "Delivery/Presentation/CargoShotPath.h"

namespace CargoShotPath
{
	FVector FPath::LocationAt(double Alpha) const
	{
		const double Rest = 1.0 - Alpha;
		return Rest * Rest * Rest * P0 + 3.0 * Rest * Rest * Alpha * P1 + 3.0 * Rest * Alpha * Alpha * P2
			+ Alpha * Alpha * Alpha * P3;
	}

	FVector FPath::DirectionAt(double Alpha) const
	{
		const double Rest = 1.0 - Alpha;
		const FVector Tangent = Rest * Rest * (P1 - P0) + 2.0 * Rest * Alpha * (P2 - P1) + Alpha * Alpha * (P3 - P2);
		if (const FVector Direction = Tangent.GetSafeNormal(); !Direction.IsZero())
		{
			return Direction;
		}
		const FVector Chord = (P3 - P0).GetSafeNormal();
		return Chord.IsZero() ? FVector::ForwardVector : Chord;
	}

	FPath Make(const FVector& Start, const FVector& StartDirection, const FVector& Target, float LaunchStraightRatio,
		float CurveHeightRatio)
	{
		const double Distance = FVector::Distance(Start, Target);
		// Without a launch straight, P1 a third along the chord keeps a flat path's speed uniform in alpha.
		const FVector P1 = LaunchStraightRatio > 0.f
			? Start + StartDirection.GetSafeNormal() * Distance * LaunchStraightRatio
			: FMath::Lerp(Start, Target, 1.0 / 3.0);
		const FVector P2 = FMath::Lerp(Start, Target, 2.0 / 3.0) + FVector::UpVector * Distance * CurveHeightRatio;
		return FPath{ Start, P1, P2, Target };
	}

	double LaunchProgress(double TimeShare, double StartSpeedShare, double EaseExponent)
	{
		return StartSpeedShare * TimeShare + (1.0 - StartSpeedShare) * FMath::Pow(TimeShare, EaseExponent);
	}
}
