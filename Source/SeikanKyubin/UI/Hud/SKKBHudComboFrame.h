#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "UI/HudTypes.h"

struct FSKKBScoreDrain;

/** What the COMBO widget reads for one tick: the combo state of one score moment plus the one-shot notices that came with it. */
struct SEIKANKYUBIN_API FSKKBHudComboFrame
{
	double Pool = 0.0;
	float Mult = 1.f;
	float MultMax = 1.f;
	float ComboTimeLeft = 0.f;
	float ComboWindowSeconds = 0.f;
	bool bComboActive = false;

	TArray<FHudEventLine> NewEvents;
	TOptional<FHudSettle> Settle;
	bool bReset = false;

	static FSKKBHudComboFrame FromDrain(const FSKKBScoreDrain& Drain);
};

namespace SKKBHudCombo
{
	/** The timer fill, 0 to 1; an empty window gives 0. */
	SEIKANKYUBIN_API float TimerRatio(float TimeLeft, float WindowSeconds);
}
