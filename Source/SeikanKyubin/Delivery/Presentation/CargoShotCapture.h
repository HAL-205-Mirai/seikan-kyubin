#pragma once

#include "CoreMinimal.h"

/**
 * Pure timing of the gate shot's capture layer: remaining real seconds, the closing ramp, the lock ring angle and the
 * fade-in share.
 */
namespace SKKBCargoShotCapture
{
	/** Ring speed at launch and at arrival, deg per real second (the prototype's ring.idleDegS and ring.fullDegS). */
	inline constexpr double RingIdleDegS = 30.0;
	inline constexpr double RingFullDegS = 120.0;

	/** Remaining real seconds = remaining game seconds / effective time dilation; 0 when none remain; a dilation of 0 or less counts as 1. */
	SEIKANKYUBIN_API double RemainingRealS(double RemainingGameS, double TimeDilation);
	/** 0 to 1 over the last ClosingS real seconds before arrival: clamp01(1 - RemainingS / ClosingS); ClosingS <= 0 gives 1. */
	SEIKANKYUBIN_API double ClosingAt(double RemainingS, double ClosingS);
	/** Degrees the lock ring turns over DeltaRealS: CurrentDeg + lerp(30, 120, Progress) * DeltaRealS. */
	SEIKANKYUBIN_API double RingAngleAt(double CurrentDeg, double Progress, double DeltaRealS);
	/** Fade-in share: clamp01(AgeS / FadeInS); FadeInS <= 0 gives 1. */
	SEIKANKYUBIN_API double FadeInAt(double AgeS, double FadeInS);
}
