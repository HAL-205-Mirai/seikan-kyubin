#pragma once

#include "CoreMinimal.h"
#include "SKKBHudScoreCounter.generated.h"

/** Tunable motion of the SCORE count-up; the defaults are the prototype's ORDER `countUp` step. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudScoreCounterParams
{
	GENERATED_BODY()

	/** Seconds the shown value takes to reach a new target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Score|Count Up", meta = (ClampMin = "0.0", Units = "s"))
	float DurationS = 0.24f;

	/** Extra scale of the value text at the middle of the count-up (0.055 is 5.5 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Score|Count Up", meta = (ClampMin = "0.0"))
	float PulseScale = 0.055f;
};

/** Counts the shown score up to its target with ease-out-cubic. A lower target (a score reset) snaps. */
struct SEIKANKYUBIN_API FSKKBHudScoreCounter
{
	/** Moves the clock by DeltaS with the current target. The first call snaps to the target. */
	void Advance(double InTarget, float DeltaS, const FSKKBHudScoreCounterParams& Params);

	double GetDisplayed() const { return Displayed; }

	/** 1 at rest; 1 + PulseScale at the middle of a count-up. */
	float GetPulseScale(const FSKKBHudScoreCounterParams& Params) const;

	bool IsCounting() const { return bCounting; }

private:
	double Displayed = 0.0;
	double From = 0.0;
	double Target = 0.0;
	float ElapsedS = 0.f;
	float Progress01 = 1.f;
	bool bStarted = false;
	bool bCounting = false;
};

namespace SKKBHudScore
{
	/** A whole number zero-filled to six digits, no separator; more digits print in full. */
	SEIKANKYUBIN_API FText FormatScore(double Score);

	/** The SCORE target to show: a higher total waits while a combo ghost flies to SCORE; a lower one shows at once. */
	SEIKANKYUBIN_API double ShownTarget(double Total, double Shown, bool bGhostFlying);
}
