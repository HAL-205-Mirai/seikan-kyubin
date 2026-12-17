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
	 * Evaluates the flame's colour state. Throttle, Burner and AfterburnerMix are the drive levels
	 * (FSKKBExhaustLevels::Throttle, ::Burner and ::AfterburnerMix), not the effective throttle; WarpMix is 0-1 and
	 * WarpPhase is in cycles, any value. Each family goes linearly from low to full by the throttle (or the afterburner,
	 * whichever is higher), then through white to the burner colour as AfterburnerMix rises; Burner only lifts the
	 * thruster plate, so a drift boost does not use the burner colours. Above a warp mix of 0.0001 the HUD rainbow pulls
	 * the nozzle tint, the root glow and the sparkles toward it (the sparkles from 0.001). Computed in double in linear
	 * RGB, returned as float.
	 */
	SEIKANKYUBIN_API FSKKBExhaustColours Evaluate(float Throttle, float Burner, float AfterburnerMix, float WarpMix,
		float WarpPhase, const USKKBShipTuning& Tuning);

	/**
	 * One warp rainbow slot in the HUD speed bar mode (colorState.js's warpSlotToLinearRgb with hWarpPalette 'ui_bar'):
	 * the pure hue wheel mixed toward white in linear by UiScale * Saturation, times Val^2.2. Hue is in cycles and wraps.
	 */
	SEIKANKYUBIN_API FLinearColor WarpSlot(float Hue, float UiScale, float Val, float Saturation);
}
