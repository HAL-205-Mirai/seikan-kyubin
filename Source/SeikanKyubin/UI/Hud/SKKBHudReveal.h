#pragma once

#include "CoreMinimal.h"
#include "SKKBHudReveal.generated.h"

/** The HUD's fades around a round, in game-time seconds. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudRevealTuning
{
	GENERATED_BODY()

	/** The HUD fades in over this after the round's opening. */
	UPROPERTY(EditAnywhere, Category = "Reveal", meta = (ClampMin = 0, Units = "s"))
	float FadeInS = 1.f;

	/** The HUD fades out over this from the round's end. */
	UPROPERTY(EditAnywhere, Category = "Reveal", meta = (ClampMin = 0, Units = "s"))
	float FadeOutS = 1.f;

	/** Without an ending view, the HUD fades in again this long after the round's end. */
	UPROPERTY(EditAnywhere, Category = "Reveal", meta = (ClampMin = 0, Units = "s"))
	float ReturnAfterEndS = 5.f;
};

/** Where the round is, read from the round clock. */
struct FSKKBHudRoundPhase
{
	bool bWaiting = false;
	TOptional<float> IntroAgeS;
	float IntroDurationS = 0.f;
	TOptional<float> EndAgeS;
	bool bEndingViewFollows = false;
};

namespace SKKBHudReveal
{
	/** The HUD panels' opacity, 0 to 1. */
	SEIKANKYUBIN_API float At(const FSKKBHudRoundPhase& Phase, const FSKKBHudRevealTuning& Tuning);
}
