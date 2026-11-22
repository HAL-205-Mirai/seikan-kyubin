#include "Delivery/SpecialCargoRun.h"

namespace SpecialCargoRun
{
	bool SegmentHitsSphere(const FVector& From, const FVector& To, const FSpecialCargoSphere& Sphere)
	{
		const FVector ClosestPoint = FMath::ClosestPointOnSegment(Sphere.Centre, From, To);
		return FVector::DistSquared(ClosestPoint, Sphere.Centre) <= FMath::Square(Sphere.Radius);
	}

	TOptional<FSpecialCargoPair> PickDistinctPair(int32 Count, FRandomStream& Stream)
	{
		if (Count < 2)
		{
			return {};
		}
		FSpecialCargoPair Pair;
		Pair.PickupIndex = Stream.RandRange(0, Count - 1);
		// Draw from the Count - 1 others, then skip over the pickup index.
		Pair.DeliveryIndex = Stream.RandRange(0, Count - 2);
		if (Pair.DeliveryIndex >= Pair.PickupIndex)
		{
			++Pair.DeliveryIndex;
		}
		return Pair;
	}
}
