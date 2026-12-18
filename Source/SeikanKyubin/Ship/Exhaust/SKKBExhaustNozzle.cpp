#include "Ship/Exhaust/SKKBExhaustNozzle.h"

float SKKBExhaustNozzle::UnitsToCm(const float ModelRadiusM)
{
	return UnitsToCmAtMeasured * (ModelRadiusM / MeasuredAtModelRadiusM);
}
