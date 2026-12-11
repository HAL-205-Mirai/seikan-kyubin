#include "UI/Hud/SKKBHudScoreCounter.h"

void FSKKBHudScoreCounter::Advance(double InTarget, float DeltaS, const FSKKBHudScoreCounterParams& Params)
{
	if (!bStarted || InTarget < Target || Params.DurationS <= 0.f)
	{
		bStarted = true;
		bCounting = false;
		Displayed = From = Target = InTarget;
		Progress01 = 1.f;
		return;
	}
	if (InTarget > Target)
	{
		From = Displayed;
		Target = InTarget;
		ElapsedS = 0.f;
		bCounting = true;
	}
	if (!bCounting)
	{
		return;
	}
	ElapsedS += DeltaS;
	Progress01 = FMath::Clamp(ElapsedS / Params.DurationS, 0.f, 1.f);
	const double Eased = 1.0 - FMath::Cube(1.0 - Progress01);
	Displayed = From + (Target - From) * Eased;
	bCounting = Progress01 < 1.f;
}

float FSKKBHudScoreCounter::GetPulseScale(const FSKKBHudScoreCounterParams& Params) const
{
	return bCounting ? 1.f + Params.PulseScale * FMath::Sin(PI * Progress01) : 1.f;
}

FText SKKBHudScore::FormatScore(double Score)
{
	return FText::FromString(FString::Printf(TEXT("%06lld"), FMath::RoundToInt64(Score)));
}

double SKKBHudScore::ShownTarget(double Total, double Shown, bool bGhostFlying)
{
	return bGhostFlying && Total > Shown ? Shown : Total;
}
