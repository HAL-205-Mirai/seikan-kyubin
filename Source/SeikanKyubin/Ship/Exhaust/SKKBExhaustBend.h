#pragma once

#include "CoreMinimal.h"

class USKKBShipTuning;

struct SEIKANKYUBIN_API FSKKBExhaustBend
{
	/** SwingRateDegS: X = yaw right, Y = pitch up, in the exhaust's frame. Returns the bend in deg in the same axes. */
	const FVector2f& Advance(const FVector2f& SwingRateDegS, float DeltaSeconds, const USKKBShipTuning& Tuning);
	void Reset();
	const FVector2f& GetBendDeg() const { return BendDeg; }

private:
	FVector2f BendDeg = FVector2f::ZeroVector;
};
