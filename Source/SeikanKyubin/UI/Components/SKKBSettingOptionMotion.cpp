#include "UI/Components/SKKBSettingOptionMotion.h"

namespace
{
	float Progress(float ElapsedSeconds, float DurationSeconds)
	{
		return DurationSeconds > 0.f ? FMath::Clamp(ElapsedSeconds / DurationSeconds, 0.f, 1.f) : 1.f;
	}
}

void FSKKBSettingOptionMotion::Press()
{
	Mode = EMode::Pressing;
	ElapsedSeconds = 0.f;
	StartScale = Scale;
	if (PressSeconds <= 0.f)
	{
		Scale = PressScale;
	}
}

void FSKKBSettingOptionMotion::Release()
{
	Mode = EMode::Releasing;
	ElapsedSeconds = 0.f;
	Scale = PressScale;
}

void FSKKBSettingOptionMotion::Cancel()
{
	Mode = EMode::Idle;
	Scale = 1.f;
}

bool FSKKBSettingOptionMotion::Advance(float DeltaSeconds)
{
	if (Mode == EMode::Pressing)
	{
		if (ElapsedSeconds >= PressSeconds)
		{
			return false;
		}
		ElapsedSeconds = FMath::Min(PressSeconds, ElapsedSeconds + DeltaSeconds);
		Scale = FMath::Lerp(StartScale, PressScale, Progress(ElapsedSeconds, PressSeconds));
		return true;
	}
	if (Mode == EMode::Releasing)
	{
		if (ElapsedSeconds < ReboundSeconds)
		{
			Scale = ReboundScale - (ReboundScale - PressScale) * FMath::Square(1.f - Progress(ElapsedSeconds, ReboundSeconds));
		}
		else
		{
			const float Remaining = SettleSeconds > 0.f ? 1.f - (ElapsedSeconds - ReboundSeconds) / SettleSeconds : 0.f;
			Scale = 1.f + (ReboundScale - 1.f) * FMath::Square(FMath::Max(0.f, Remaining));
		}
		if (ElapsedSeconds >= ReboundSeconds + SettleSeconds)
		{
			Mode = EMode::Idle;
		}
		ElapsedSeconds += DeltaSeconds;
		return true;
	}
	return false;
}
