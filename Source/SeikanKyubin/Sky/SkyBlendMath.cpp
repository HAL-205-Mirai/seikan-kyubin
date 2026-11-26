#include "Sky/SkyBlendMath.h"

#include "Algo/MinElement.h"
#include "Algo/StableSort.h"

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

TArray<float> SkyBlendMath::SmoothWeights(TConstArrayView<float> CurrentWeights, TConstArrayView<float> TargetWeights, double BlendTimeS, double DeltaSeconds)
{
	if (BlendTimeS <= 0.0)
	{
		return TArray<float>(TargetWeights);
	}

	const float Step = static_cast<float>(1.0 - FMath::Exp(-DeltaSeconds / BlendTimeS));
	TArray<float> Result;
	Result.Reserve(TargetWeights.Num());
	for (int32 Slot = 0; Slot < TargetWeights.Num(); ++Slot)
	{
		Result.Add(FMath::Lerp(CurrentWeights[Slot], TargetWeights[Slot], Step));
	}
	return Result;
}

double SkyBlendMath::OffsetFromMidpointCm(double FarWeight, double TransitionLengthCm)
{
	// Two systems: FarWeight = 1 / (1 + exp(dDistance / L)), and dDistance grows by 2 cm per cm moved from the midpoint.
	return 0.5 * TransitionLengthCm * FMath::Loge(1.0 / FarWeight - 1.0);
}

TStaticArray<int32, 2> SkyBlendMath::NearestTwoSlots(TConstArrayView<double> DistancesCm)
{
	TArray<int32, TInlineAllocator<SlotCount>> ByDistance;
	for (int32 Slot = 0; Slot < DistancesCm.Num(); ++Slot)
	{
		ByDistance.Add(Slot);
	}
	Algo::StableSortBy(ByDistance, [DistancesCm](const int32 Slot) { return DistancesCm[Slot]; });

	TStaticArray<int32, 2> Nearest;
	Nearest[0] = ByDistance[0];
	Nearest[1] = ByDistance.IsValidIndex(1) ? ByDistance[1] : ByDistance[0];
	return Nearest;
}

FLinearColor SkyBlendMath::AtLuminance(const FLinearColor& Colour, const float Luminance)
{
	const float Current = Colour.GetLuminance();
	if (Current <= UE_SMALL_NUMBER) return FLinearColor(Luminance, Luminance, Luminance);
	const float Scale = Luminance / Current;
	return FLinearColor(Colour.R * Scale, Colour.G * Scale, Colour.B * Scale);
}
