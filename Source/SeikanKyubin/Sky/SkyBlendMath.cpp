#include "Sky/SkyBlendMath.h"

#include "Algo/MinElement.h"

namespace
{
	double UnnormalisedWeight(double DistanceCm, double NearestCm, double TransitionLengthCm)
	{
		if (TransitionLengthCm <= 0.0)
		{
			return DistanceCm == NearestCm ? 1.0 : 0.0;
		}
		return FMath::Exp(-(DistanceCm - NearestCm) / TransitionLengthCm);
	}
}

TArray<float> SkyBlendMath::Weights(TConstArrayView<double> DistancesCm, double TransitionLengthCm)
{
	TArray<float> Result;
	if (DistancesCm.IsEmpty())
	{
		return Result;
	}

	// Measured from the nearest system, the nearest weight is 1, so the sum is never 0 and exp() never underflows to all zeros.
	const double NearestCm = *Algo::MinElement(DistancesCm);
	TArray<double, TInlineAllocator<SlotCount>> Unnormalised;
	double Sum = 0.0;
	for (const double DistanceCm : DistancesCm)
	{
		Sum += Unnormalised.Add_GetRef(UnnormalisedWeight(DistanceCm, NearestCm, TransitionLengthCm));
	}

	Result.Reserve(Unnormalised.Num());
	for (const double Weight : Unnormalised)
	{
		Result.Add(static_cast<float>(Weight / Sum));
	}
	return Result;
}
