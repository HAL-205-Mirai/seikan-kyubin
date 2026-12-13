#include "UI/Hud/SKKBSpeedMeterMotion.h"

int32 SKKBSpeedMeterMotion::Level(float Energy01, TConstArrayView<float> Thresholds)
{
	int32 Level = 0;
	for (const float Threshold : Thresholds)
	{
		Level += Energy01 >= Threshold ? 1 : 0;
	}
	return Level;
}

namespace
{
	constexpr int32 DriftChargeLevelCount = 3;
	constexpr float RainbowFrom01 = 0.99f;
}

FSKKBRoundLook SKKBSpeedMeterMotion::DialLook(float SpeedMs, float CruiseCapMs, float BoostCapMs, float ExpresswayTopSpeedMs)
{
	constexpr int32 LastRound = 2;
	const float RoundEnds[LastRound + 1] = { CruiseCapMs, BoostCapMs, ExpresswayTopSpeedMs };
	FSKKBRoundLook Look;
	while (Look.Segment < LastRound && SpeedMs >= RoundEnds[Look.Segment])
	{
		++Look.Segment;
	}
	const float RoundStart = Look.Segment > 0 ? RoundEnds[Look.Segment - 1] : 0.f;
	const float RoundLength = FMath::Max(RoundEnds[Look.Segment] - RoundStart, 1.f);
	Look.SegmentFill01 = FMath::Clamp((SpeedMs - RoundStart) / RoundLength, 0.f, 1.f);
	Look.bHasBack = Look.Segment >= 1;
	Look.bRainbow = Look.Segment == LastRound && Look.SegmentFill01 >= RainbowFrom01;
	return Look;
}

FSKKBRoundLook SKKBSpeedMeterMotion::DriftLook(float Displayed01)
{
	const float Scaled = FMath::Clamp(Displayed01, 0.f, 1.f) * DriftChargeLevelCount;
	FSKKBRoundLook Look;
	Look.Segment = FMath::Min(FMath::FloorToInt(Scaled + 1e-4f), DriftChargeLevelCount - 1);
	Look.SegmentFill01 = FMath::Clamp(Scaled - Look.Segment, 0.f, 1.f);
	Look.bHasBack = Look.Segment >= 1;
	Look.bRainbow = Displayed01 >= RainbowFrom01;
	return Look;
}

float SKKBSpeedMeterMotion::Pulse01(float Seconds, float Hz, const FSKKBSpeedMeterMotionParams& Params)
{
	const float Rise = FMath::Clamp(Params.PulseRiseFraction, 0.f, 1.f);
	const float Phase = FMath::Frac(Seconds * Hz + Rise);
	if (Phase < Rise)
	{
		return Phase / Rise;
	}
	return FMath::Square(1.f - (Phase - Rise) / (1.f - Rise));
}

float SKKBSpeedMeterMotion::Approach(float Displayed, float Target, float DeltaSeconds, float InterpSpeed)
{
	return Displayed < 0.f ? Target : FMath::FInterpTo(Displayed, Target, DeltaSeconds, InterpSpeed);
}

float SKKBSpeedMeterMotion::Impulse01(float SpeedMs, float MaxSpeedMs, float RampMs)
{
	if (RampMs <= 0.f)
	{
		return SpeedMs >= MaxSpeedMs ? 1.f : 0.f;
	}
	return FMath::Clamp((SpeedMs - (MaxSpeedMs - RampMs)) / RampMs, 0.f, 1.f);
}

float SKKBSpeedMeterMotion::OverSpeed01(float SpeedMs, float MaxSpeedMs, float OverSpeedMs)
{
	return Impulse01(SpeedMs, OverSpeedMs, OverSpeedMs - MaxSpeedMs);
}

FSKKBSpeedMeterMotionOutput SKKBSpeedMeterMotion::Step(FSKKBSpeedMeterMotionState& State, float Energy01, bool bAfterburner,
	float DeltaSeconds, const FSKKBSpeedMeterMotionParams& Params, TConstArrayView<float> Thresholds)
{
	const bool bBurning = bAfterburner && Energy01 > 0.f;
	State.DisplayedEnergy01 = Approach(State.DisplayedEnergy01, Energy01, DeltaSeconds, Params.FillInterpSpeed);
	State.bRainbow = State.DisplayedEnergy01 >= RainbowFrom01 || (State.bRainbow && bBurning);
	State.BurnSeconds = (bBurning && State.bBurning) ? State.BurnSeconds + DeltaSeconds : 0.f;
	State.bBurning = bBurning;

	FSKKBSpeedMeterMotionOutput Output;
	Output.Level = Level(State.DisplayedEnergy01, Thresholds);
	Output.bRainbow = State.bRainbow;
	Output.bBurning = bBurning;
	Output.DisplayedEnergy01 = State.DisplayedEnergy01;
	if (!bBurning)
	{
		return Output;
	}

	const float Pulse = Pulse01(State.BurnSeconds, Params.BurnFlashHz, Params);
	Output.Glow01 = Params.bBurnFlashGlow ? Pulse : 0.f;
	Output.TextScale = 1.f + Params.TextPulseAmount * Pulse;
	Output.Flash01 = Pulse;
	Output.HeadGlow01 = 1.f;
	return Output;
}
