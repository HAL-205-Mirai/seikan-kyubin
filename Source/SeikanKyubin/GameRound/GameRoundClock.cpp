#include "GameRound/GameRoundClock.h"

bool GameRoundClock::ResolveEnabled(int32 ConsoleOverride, bool bSettingEnabled)
{
	return ConsoleOverride >= 0 ? ConsoleOverride != 0 : bSettingEnabled;
}

void GameRoundClock::Start(FGameRoundClockState& State, float DurationS, bool bEnabled)
{
	State.TimeLeftS = FMath::Max(0.f, DurationS);
	State.bRunning = bEnabled;
	State.bEnded = false;
}

bool GameRoundClock::Step(FGameRoundClockState& State, float Dt)
{
	if (!State.bRunning || Dt <= 0.f)
	{
		return false;
	}
	State.TimeLeftS = FMath::Max(0.f, State.TimeLeftS - Dt);
	if (State.TimeLeftS > 0.f)
	{
		return false;
	}
	State.bRunning = false;
	State.bEnded = true;
	return true;
}
