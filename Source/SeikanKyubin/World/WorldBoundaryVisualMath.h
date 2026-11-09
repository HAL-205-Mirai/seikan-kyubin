#pragma once

#include "CoreMinimal.h"

namespace WorldBoundaryVisualMath
{
inline float RippleAge(double StartTime, double CurrentTime)
{
	if (StartTime < 0.0) return -1.0f;
	return static_cast<float>(FMath::Clamp(CurrentTime - StartTime, 0.0, static_cast<double>(TNumericLimits<float>::Max())));
}
}
