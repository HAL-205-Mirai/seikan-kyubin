#include "UI/Hud/SKKBHudMissionMotion.h"

#include "UI/Hud/SKKBHudOrderMotion.h"

float FSKKBHudMissionFade::Advance(bool bShow, float DeltaS)
{
	if (bShow)
	{
		ShownS += DeltaS;
		HiddenS = 0.f;
	}
	else
	{
		HiddenS += DeltaS;
	}
	FadeInProgress = FadeInS > 0.f ? SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::EaseOutCubic, FMath::Clamp(ShownS / FadeInS, 0.f, 1.f)) : 1.f;
	FadeOutFactor = bShow ? 1.f : (FadeOutS > 0.f ? 1.f - FMath::Clamp(HiddenS / FadeOutS, 0.f, 1.f) : 0.f);
	if (!bShow && FadeOutFactor <= 0.f)
	{
		ShownS = 0.f;
		return 0.f;
	}
	return FadeInProgress * FadeOutFactor;
}

float FSKKBHudMissionFade::SlideY() const
{
	return SlideInFromY * (1.f - FadeInProgress) + SlideOutToY * (1.f - FadeOutFactor);
}
