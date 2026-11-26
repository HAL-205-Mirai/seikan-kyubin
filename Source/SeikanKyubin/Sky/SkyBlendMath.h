#pragma once

#include "CoreMinimal.h"

namespace SkyBlendMath
{
	/** Sky slots in MF_SpaceSky and MPC_Sky (SkyWeight0..2). */
	inline constexpr int32 SlotCount = 3;

	/**
	 * One weight per distance, summing to 1: exp(-(d - nearest) / TransitionLengthCm), normalised.
	 * A transition length of 0 or less gives the nearest distance all the weight.
	 */
	SEIKANKYUBIN_API TArray<float> Weights(TConstArrayView<double> DistancesCm, double TransitionLengthCm);

	/**
	 * Moves each weight toward its target by 1 - exp(-DeltaSeconds / BlendTimeS), so weights that sum to 1 keep summing to 1.
	 * A blend time of 0 or less returns the targets.
	 */
	SEIKANKYUBIN_API TArray<float> SmoothWeights(TConstArrayView<float> CurrentWeights, TConstArrayView<float> TargetWeights, double BlendTimeS, double DeltaSeconds);

	/** Between two systems: how far from their midpoint, along the line joining them, the farther sky's weight is FarWeight (0 < FarWeight <= 0.5). */
	SEIKANKYUBIN_API double OffsetFromMidpointCm(double FarWeight, double TransitionLengthCm);

	/** The slots of the two smallest distances, nearest first; equal distances keep slot order, and a single distance fills both. */
	SEIKANKYUBIN_API TStaticArray<int32, 2> NearestTwoSlots(TConstArrayView<double> DistancesCm);

	/** The colour's hue at the given luminance; black has no hue and gives grey. */
	SEIKANKYUBIN_API FLinearColor AtLuminance(const FLinearColor& Colour, float Luminance);
}
