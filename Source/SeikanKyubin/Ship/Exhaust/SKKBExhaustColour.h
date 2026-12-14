#pragma once

#include "CoreMinimal.h"

class USKKBShipTuning;

/**
 * The exhaust's colours for one frame, all linear with alpha 1: the prototype's colorState.js flame families plus the
 * colours its root glow, sparkles, thruster plate and bounce light take from them (Candidate H). Thruster is the lit
 * plate's colour; the rest colour and the fade to it are the component's.
 */
struct FSKKBExhaustColours
{
	FLinearColor Core;
	FLinearColor Teeth;
	FLinearColor Deep;
	FLinearColor NozzleTint;
	FLinearColor Thruster;
	FLinearColor Light;
	FLinearColor RootCore;
	FLinearColor RootRim;
	FLinearColor Sparkle[5];
};

namespace SKKBExhaustColour
{
	/**
	 * Evaluates the flame's colour state. Throttle and Burner are the drive levels (FSKKBExhaustLevels::Throttle and
	 * ::Burner, the prototype's curThrottle and curBurner), not the effective throttle; WarpMix is 0-1 and WarpPhase is
	 * in cycles, any value. The low and full families blend in OKLab with the settled bright_core lift, the burner joins
	 * on the shorter OKLCh hue arc, and above a warp mix of 0.0001 the HUD rainbow pulls the nozzle tint, the root glow
	 * and the sparkles toward it (the sparkles from 0.001). Computed in double, returned as float.
	 */
	SEIKANKYUBIN_API FSKKBExhaustColours Evaluate(float Throttle, float Burner, float WarpMix, float WarpPhase,
		const USKKBShipTuning& Tuning);

	/**
	 * One warp rainbow slot in the HUD speed bar mode (colorState.js's warpSlotToLinearRgb with hWarpPalette 'ui_bar'):
	 * the pure hue wheel mixed toward white in linear by UiScale * Saturation, times Val^2.2. Hue is in cycles and wraps.
	 */
	SEIKANKYUBIN_API FLinearColor WarpSlot(float Hue, float UiScale, float Val, float Saturation);
}
