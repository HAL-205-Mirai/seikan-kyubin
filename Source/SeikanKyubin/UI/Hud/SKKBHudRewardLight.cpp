#include "UI/Hud/SKKBHudRewardLight.h"

#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Progression/SKKBRewardFxComponent.h"

namespace
{
	// The star grows over this share of StarS, then shrinks over the rest.
	constexpr float StarRiseShare = 0.3f;

	float Ramp(const float Value, const float From, const float To)
	{
		return FMath::Clamp((Value - From) / (To - From), 0.f, 1.f);
	}

	float RewardLightEaseOutCubic(const float T) { return 1.f - FMath::Cube(1.f - T); }
	float EaseOutQuad(const float T) { return 1.f - FMath::Square(1.f - T); }
	float EaseInQuad(const float T) { return T * T; }

	float EaseOutBack(const float T)
	{
		constexpr float C1 = 1.70158f;
		constexpr float C3 = C1 + 1.f;
		return 1.f + C3 * FMath::Cube(T - 1.f) + C1 * FMath::Square(T - 1.f);
	}

	void ApplyWaiting(FSKKBHudRewardLightLook& Look, const float SinceGainS, const float FlashDelayS, const FSKKBHudRewardLightTuning& Tuning)
	{
		const float FadeProgress = Ramp(SinceGainS, 0.f, Tuning.FadeInS);
		Look.Scale = 1.f + (Tuning.FadeScale - 1.f) * FMath::Sin(PI * FadeProgress);
		if (SinceGainS < Tuning.FadeInS)
		{
			Look.Light = Tuning.HoldFrom * Look.FadeIn;
			return;
		}
		const float FlashAtS = SinceGainS + FMath::Max(FlashDelayS, 0.f);
		const float Charge = FMath::Lerp(Tuning.HoldFrom, Tuning.HoldTo, EaseInQuad(Ramp(SinceGainS, Tuning.FadeInS, FlashAtS)));
		const float Pulse = Tuning.PulseAmount * FMath::Sin(2.f * PI * Tuning.PulseHz * (SinceGainS - Tuning.FadeInS));
		Look.Light = Charge + Pulse;
	}

	void ApplyFlashes(FSKKBHudRewardLightLook& Look, const float SinceFlashS, const FSKKBHudRewardLightTuning& Tuning)
	{
		const float Flash2StartS = Tuning.GetFlash2StartS();
		const float SettleStartS = Tuning.GetSettleStartS();
		if (SinceFlashS < Tuning.Flash1S)
		{
			Look.Light = 1.f;
			Look.White = 1.f;
			Look.Scale = Tuning.Flash1Scale;
		}
		else if (SinceFlashS < Flash2StartS)
		{
			Look.Ink = Tuning.DarkInk;
		}
		else if (SinceFlashS < SettleStartS)
		{
			Look.Light = 1.f;
			Look.White = 1.f;
			Look.Scale = Tuning.Flash2Scale;
		}
		else
		{
			Look.Scale = FMath::Lerp(Tuning.Flash2Scale, 1.f, EaseOutBack(Ramp(SinceFlashS, SettleStartS, SettleStartS + Tuning.SettleS)));
		}
		Look.LevelScale = FMath::Lerp(Tuning.LevelPunch, 1.f, RewardLightEaseOutCubic(Ramp(SinceFlashS, 0.f, Tuning.LevelPunchS)));

		const float SinceFlash2S = SinceFlashS - Flash2StartS;
		if (SinceFlash2S >= 0.f && SinceFlash2S <= Tuning.RingS)
		{
			const float RingProgress = SinceFlash2S / Tuning.RingS;
			Look.RingScale = FMath::Lerp(1.f, Tuning.RingToScale, RewardLightEaseOutCubic(RingProgress));
			Look.RingOpacity = 1.f - EaseOutQuad(RingProgress);
		}
		if (SinceFlash2S >= 0.f && SinceFlash2S <= Tuning.StarS)
		{
			const float StarProgress = SinceFlash2S / Tuning.StarS;
			const float Rise = EaseOutBack(Ramp(StarProgress, 0.f, StarRiseShare));
			Look.StarScale = FMath::Max(Rise * (1.f - EaseInQuad(Ramp(StarProgress, StarRiseShare, 1.f))), 0.f);
		}
	}
}

float FSKKBHudRewardLightTuning::GetFlashEndS() const
{
	const float Flash2StartS = GetFlash2StartS();
	return FMath::Max(FMath::Max(GetSettleStartS() + SettleS, LevelPunchS), Flash2StartS + FMath::Max(RingS, StarS));
}

void FSKKBHudRewardLight::Start()
{
	*this = FSKKBHudRewardLight();
	bActive = true;
}

bool FSKKBHudRewardLight::Advance(const float DeltaS, const float InFlashDelayS, const FSKKBHudRewardLightTuning& Tuning)
{
	if (!bActive)
	{
		return false;
	}
	SinceGainS += DeltaS;
	FlashDelayS = InFlashDelayS;
	if (SinceFlashS)
	{
		*SinceFlashS += DeltaS;
		bActive = *SinceFlashS < Tuning.GetFlashEndS();
	}
	else if (SinceGainS >= Tuning.FadeInS && FlashDelayS <= 0.f)
	{
		SinceFlashS = 0.f;
		return true;
	}
	return false;
}

FSKKBHudRewardLightLook FSKKBHudRewardLight::GetLook(const FSKKBHudRewardLightTuning& Tuning) const
{
	return bActive ? SKKBHudRewardLight::LookAt(SinceGainS, FlashDelayS, SinceFlashS, Tuning) : FSKKBHudRewardLightLook();
}

FSKKBHudRewardLightLook SKKBHudRewardLight::LookAt(const float SinceGainS, const float FlashDelayS, const TOptional<float> SinceFlashS,
	const FSKKBHudRewardLightTuning& Tuning)
{
	FSKKBHudRewardLightLook Look;
	Look.FadeIn = RewardLightEaseOutCubic(Ramp(SinceGainS, 0.f, Tuning.FadeInS));
	Look.bShowNewLevel = SinceFlashS.IsSet();
	if (SinceFlashS)
	{
		ApplyFlashes(Look, *SinceFlashS, Tuning);
	}
	else
	{
		ApplyWaiting(Look, SinceGainS, FlashDelayS, Tuning);
	}
	return Look;
}

float SKKBHudRewardLight::FlashDelayS(const UWorld* World, TFunctionRef<bool(const FPlanetReward&)> IsSlotReward)
{
	const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
	const USKKBRewardFxComponent* RewardFx = GameState ? GameState->GetRewardFx() : nullptr;
	return RewardFx ? RewardFx->GetHudFlashDelayS(IsSlotReward) : 0.f;
}

float SKKBHudRewardLight::WorldDeltaS(const UWorld* World)
{
	return World && !World->IsPaused() ? World->GetDeltaSeconds() : 0.f;
}

FVector2D SKKBHudRewardMote::PointAt(const FVector2D& Start, const FVector2D& End, const float ArcPx, const float U)
{
	const FVector2D Control((Start.X + End.X) * 0.5, FMath::Min(Start.Y, End.Y) - ArcPx);
	const float V = 1.f - U;
	return V * V * Start + 2.f * V * U * Control + U * U * End;
}

float SKKBHudRewardMote::EaseInOutCubic(const float T)
{
	return T < 0.5f ? 4.f * T * T * T : 1.f - FMath::Cube(-2.f * T + 2.f) * 0.5f;
}
