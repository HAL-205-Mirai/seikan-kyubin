#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "UI/Hud/SKKBHudComboState.h"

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

/** The two fills of the timer bar: pink follows the true value, yellow is a delayed value that never rises above pink. */
struct SEIKANKYUBIN_API FSKKBHudComboTimerBar
{
	/** Moves both fills one tick toward TrueRatio. A rise time of 0 or less jumps. */
	void Advance(float TrueRatio, float DeltaSeconds, float TrueRiseSeconds, float DelayedRiseSeconds);

	float GetTrue() const { return True; }
	float GetDelayed() const { return Delayed; }

	void Reset();

private:
	float True = 0.f;
	float Delayed = 0.f;
};

namespace SKKBHudCombo
{
	/** The timer fill, 0 to 1; an empty window gives 0. */
	SEIKANKYUBIN_API float TimerRatio(float TimeLeft, float WindowSeconds);

	/** The render translation, in the ghost's own units, that puts the ink's right edge and mid height on the target; a scale of 0 or less gives zero. */
	SEIKANKYUBIN_API FVector2D GhostLandingOffset(const FVector2D& GhostInkCentreAbsolute, const FVector2D& TargetAbsolute, float GhostLayoutScale, float InkWidth);
}
