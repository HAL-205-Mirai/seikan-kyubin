#include "Delivery/Presentation/SlowMotion.h"

#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Kismet/KismetMathLibrary.h"

float SlowMotion::ScaleAt(const USlowMotionPreset& Preset, float ElapsedRealS, float StartScale)
{
	if (ElapsedRealS < Preset.EaseInS)
	{
		return UKismetMathLibrary::Ease(StartScale, Preset.TimeScale, ElapsedRealS / Preset.EaseInS, Preset.EaseInFunc);
	}
	const float EaseOutStartS = Preset.EaseInS + Preset.HoldS;
	if (ElapsedRealS < EaseOutStartS)
	{
		return Preset.TimeScale;
	}
	if (ElapsedRealS < Preset.GetTotalDurationS())
	{
		return UKismetMathLibrary::Ease(Preset.TimeScale, 1.f, (ElapsedRealS - EaseOutStartS) / Preset.EaseOutS, Preset.EaseOutFunc);
	}
	return 1.f;
}
