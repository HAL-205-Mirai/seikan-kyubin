#pragma once

#include "CoreMinimal.h"

struct FSpecialCargoSphere
{
	FVector Centre = FVector::ZeroVector;
	double Radius = 0.0;
};

struct FSpecialCargoPair
{
	int32 PickupIndex = INDEX_NONE;
	int32 DeliveryIndex = INDEX_NONE;
};

namespace SpecialCargoRun
{
	/** True when any point of the segment From-To lies inside or on the sphere. */
	SEIKANKYUBIN_API bool SegmentHitsSphere(const FVector& From, const FVector& To, const FSpecialCargoSphere& Sphere);

	/** Two distinct indices in [0, Count); unset when Count < 2. */
	SEIKANKYUBIN_API TOptional<FSpecialCargoPair> PickDistinctPair(int32 Count, FRandomStream& Stream);
}
