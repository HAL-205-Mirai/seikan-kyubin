#include "UI/Hud/SKKBHudReveal.h"

namespace
{
	constexpr float CubicExponent = 3.f;

	/** 0 before the fade starts, 1 once it is over; a fade of no length is a step. */
	float FadeProgress(float SinceStartS, float FadeS)
	{
		return FadeS > 0.f ? FMath::Clamp(SinceStartS / FadeS, 0.f, 1.f) : (SinceStartS >= 0.f ? 1.f : 0.f);
	}

	float FadeIn(float SinceStartS, float FadeS)
	{
		return FMath::InterpEaseOut(0.f, 1.f, FadeProgress(SinceStartS, FadeS), CubicExponent);
	}

	float FadeOut(float SinceStartS, float FadeS)
	{
		return 1.f - FMath::InterpEaseIn(0.f, 1.f, FadeProgress(SinceStartS, FadeS), CubicExponent);
	}
}

float SKKBHudReveal::At(const FSKKBHudRoundPhase& Phase, const FSKKBHudRevealTuning& Tuning)
{
	if (Phase.bWaiting)
	{
		return 0.f;
	}
	if (Phase.EndAgeS)
	{
		const bool bReturns = !Phase.bEndingViewFollows && *Phase.EndAgeS >= Tuning.ReturnAfterEndS;
		return bReturns
			? FadeIn(*Phase.EndAgeS - Tuning.ReturnAfterEndS, Tuning.FadeInS)
			: FadeOut(*Phase.EndAgeS, Tuning.FadeOutS);
	}
	return Phase.IntroAgeS ? FadeIn(*Phase.IntroAgeS - Phase.IntroDurationS, Tuning.FadeInS) : 1.f;
}
