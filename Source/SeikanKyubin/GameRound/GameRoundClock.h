#pragma once

#include "CoreMinimal.h"

/** The round's countdown as plain data, so its rules run and test without a world. */
struct FGameRoundClockState
{
	bool bRunning = false;
	bool bEnded = false;
	float TimeLeftS = 0.f;
};

namespace GameRoundClock
{
	/** The round's flag: the console override when it is 0 or 1, the project setting when it is negative. */
	SEIKANKYUBIN_API bool ResolveEnabled(int32 ConsoleOverride, bool bSettingEnabled);

	/** Fills the clock to DurationS; it counts down only when bEnabled, else it holds the full time. */
	SEIKANKYUBIN_API void Start(FGameRoundClockState& State, float DurationS, bool bEnabled);

	/** Counts a running clock down by Dt and stops it at zero. True only on the step that reaches zero. */
	SEIKANKYUBIN_API bool Step(FGameRoundClockState& State, float Dt);
}
