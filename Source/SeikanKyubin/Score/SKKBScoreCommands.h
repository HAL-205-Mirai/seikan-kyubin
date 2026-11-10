#pragma once

#include "CoreMinimal.h"

class USKKBScoreComponent;

/**
 * seikan.ScoreDebug: the score and combo's two on-screen lines (04 §6.3), for trying the rules in PIE without
 * flying the trick. Development builds only; the component calls DrawIfEnabled from its tick.
 */
namespace SKKBScoreDebug
{
#if !UE_BUILD_SHIPPING
	/** Draws the two lines for this frame when seikan.ScoreDebug is 1; draws nothing otherwise. */
	void DrawIfEnabled(const USKKBScoreComponent& Score);
#else
	/** Nothing: the debug lines are development-only. */
	inline void DrawIfEnabled(const USKKBScoreComponent&)
	{
	}
#endif
}
