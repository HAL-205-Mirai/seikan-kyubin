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
	const float In = FadeInS > 0.f ? SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::EaseOutCubic, FMath::Clamp(ShownS / FadeInS, 0.f, 1.f)) : 1.f;
	const float Out = bShow ? 1.f : (FadeOutS > 0.f ? 1.f - FMath::Clamp(HiddenS / FadeOutS, 0.f, 1.f) : 0.f);
	if (!bShow && Out <= 0.f)
	{
		ShownS = 0.f;
		return 0.f;
	}
	return In * Out;
}
