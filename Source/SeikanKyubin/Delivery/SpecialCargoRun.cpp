#include "Delivery/SpecialCargoRun.h"

namespace SpecialCargoRun
{
	bool SegmentHitsSphere(const FVector& From, const FVector& To, const FSpecialCargoSphere& Sphere)
	{
		const FVector ClosestPoint = FMath::ClosestPointOnSegment(Sphere.Centre, From, To);
		return FVector::DistSquared(ClosestPoint, Sphere.Centre) <= FMath::Square(Sphere.Radius);
	}
}
