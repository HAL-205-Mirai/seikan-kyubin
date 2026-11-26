#pragma once

#include "CoreMinimal.h"

/** The round's countdown as plain data, so its rules run and test without a world. */
struct FGameRoundClockState
{
	bool bRunning = false;
	bool bEnded = false;
	float TimeLeftS = 0.f;
	/** Seconds since the countdown reached zero; it counts from the step after that one. */
	float EndAgeS = 0.f;
};

/** The opening before the countdown. Its age keeps counting after it ends, so the HUD can time what follows it. */
struct FGameRoundIntroState
{
	bool bStarted = false;
	bool bPlaying = false;
	float AgeS = 0.f;
	float DurationS = 0.f;
};

namespace GameRoundClock
{
	SEIKANKYUBIN_API void BeginIntro(FGameRoundIntroState& Intro, float DurationS);

	/** Ages a started intro by Dt. True only on the step that ends it. */
	SEIKANKYUBIN_API bool StepIntro(FGameRoundIntroState& Intro, float Dt);

	/** The round's flag: the console override when it is 0 or 1, the project setting when it is negative. */
	SEIKANKYUBIN_API bool ResolveEnabled(int32 ConsoleOverride, bool bSettingEnabled);

	/** Fills the clock to DurationS; it counts down only when bEnabled, else it holds the full time. */
	SEIKANKYUBIN_API void Start(FGameRoundClockState& State, float DurationS, bool bEnabled);

	/** Counts a running clock down by Dt and stops it at zero, then ages the end. True only on the step that reaches zero. */
	SEIKANKYUBIN_API bool Step(FGameRoundClockState& State, float Dt);
}
