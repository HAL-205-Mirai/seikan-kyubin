#include "GameRound/GameRoundClock.h"

bool GameRoundClock::ResolveEnabled(int32 ConsoleOverride, bool bSettingEnabled)
{
	return ConsoleOverride >= 0 ? ConsoleOverride != 0 : bSettingEnabled;
}

void GameRoundClock::BeginIntro(FGameRoundIntroState& Intro, float DurationS)
{
	Intro.bStarted = true;
	Intro.bPlaying = true;
	Intro.AgeS = 0.f;
	Intro.DurationS = FMath::Max(0.f, DurationS);
}

bool GameRoundClock::StepIntro(FGameRoundIntroState& Intro, float Dt)
{
	if (!Intro.bStarted || Dt <= 0.f)
	{
		return false;
	}
	Intro.AgeS += Dt;
	if (!Intro.bPlaying || Intro.AgeS < Intro.DurationS)
	{
		return false;
	}
	Intro.bPlaying = false;
	return true;
}

void GameRoundClock::Start(FGameRoundClockState& State, float DurationS, bool bEnabled)
{
	State.TimeLeftS = FMath::Max(0.f, DurationS);
	State.bRunning = bEnabled;
	State.bEnded = false;
	State.EndAgeS = 0.f;
}

bool GameRoundClock::Step(FGameRoundClockState& State, float Dt)
{
	if (Dt <= 0.f)
	{
		return false;
	}
	if (State.bEnded)
	{
		State.EndAgeS += Dt;
		return false;
	}
	if (!State.bRunning)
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
