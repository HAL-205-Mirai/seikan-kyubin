#pragma once

#include "CoreMinimal.h"

class USeikanScoreComponent;

/**
 * seikan.ScoreDebug: the score and combo's two on-screen lines (04 §6.3), for trying the rules in PIE without
 * flying the trick. Development builds only; the component calls DrawIfEnabled from its tick.
 */
namespace SeikanScoreDebug
{
#if !UE_BUILD_SHIPPING
	/** Draws the two lines for this frame when seikan.ScoreDebug is 1; draws nothing otherwise. */
	void DrawIfEnabled(const USeikanScoreComponent& Score);
#else
	/** Nothing: the debug lines are development-only. */
	inline void DrawIfEnabled(const USeikanScoreComponent&)
	{
	}
#endif
}
