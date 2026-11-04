#pragma once

#include "CoreMinimal.h"

inline bool HudScaleStepsValid(int32 MinorStep, int32 MajorStep)
{
	return MinorStep > 0 && MajorStep > 0;
}

template <typename FTick>
void HudForEachScaleTick(int32 Min, int32 Max, int32 MinorStep, int32 MajorStep, bool bLabelMax, FTick Tick)
{
	const int64 Range = int64(Max) - int64(Min);
	for (int64 Value = Min; Value <= Max; Value += int64(MinorStep))
	{
		Tick(int32(Value), (Value - int64(Min)) % int64(MajorStep) == 0 || (bLabelMax && Value == Max));
	}
	if (bLabelMax && Range % int64(MinorStep) != 0)
	{
		Tick(Max, true);
	}
}
