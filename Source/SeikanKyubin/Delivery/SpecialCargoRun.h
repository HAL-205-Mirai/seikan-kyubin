#pragma once

#include "CoreMinimal.h"

struct FSpecialCargoSphere
{
	FVector Centre = FVector::ZeroVector;
	double Radius = 0.0;
};

namespace SpecialCargoRun
{
	/** True when any point of the segment From-To lies inside or on the sphere. */
	SEIKANKYUBIN_API bool SegmentHitsSphere(const FVector& From, const FVector& To, const FSpecialCargoSphere& Sphere);
}
