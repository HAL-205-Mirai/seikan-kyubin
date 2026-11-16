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
}
