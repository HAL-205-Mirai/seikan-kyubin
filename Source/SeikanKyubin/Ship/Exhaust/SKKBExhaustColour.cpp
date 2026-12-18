#include "Ship/Exhaust/SKKBExhaustColour.h"

#include "Ship/SKKBShipTuning.h"

namespace
{
	/** A linear-sRGB colour in double precision: the port computes in double and rounds to FLinearColor at the end. */
	struct FSKKBExhaustColour3
	{
		double R;
		double G;
		double B;
	};

	double SKKBExhaustColourClamp01(double Value)
	{
		return FMath::Min(1.0, FMath::Max(0.0, Value));
	}

	/** colorState.js's ((h % 1) + 1) % 1. */
	double SKKBExhaustColourWrap01(double Value)
	{
		return FMath::Fmod(FMath::Fmod(Value, 1.0) + 1.0, 1.0);
	}

	FSKKBExhaustColour3 SKKBExhaustColourFromLinear(const FLinearColor& Colour)
	{
		return { Colour.R, Colour.G, Colour.B };
	}

	FLinearColor SKKBExhaustColourToLinear(const FSKKBExhaustColour3& Colour)
	{
		return FLinearColor(static_cast<float>(Colour.R), static_cast<float>(Colour.G), static_cast<float>(Colour.B), 1.0f);
	}

	FSKKBExhaustColour3 SKKBExhaustColourLerp(const FSKKBExhaustColour3& From, const FSKKBExhaustColour3& To, double T)
	{
		return {
			From.R + (To.R - From.R) * T,
			From.G + (To.G - From.G) * T,
			From.B + (To.B - From.B) * T
		};
	}

	/**
	 * One flame family's colour: from Low to Full by ToFull, then through white to Burn as Heat rises (Heat 0.5 is
	 * white). Heat 1 is Burn and ToFull 1 is Full, exactly.
	 */
	FSKKBExhaustColour3 SKKBExhaustColourFamily(const FSKKBExhaustColour3& Low, const FSKKBExhaustColour3& Full,
		const FSKKBExhaustColour3& Burn, double ToFull, double Heat)
	{
		if (Heat >= 1.0)
		{
			return Burn;
		}
		const FSKKBExhaustColour3 Cruise = ToFull >= 1.0 ? Full : SKKBExhaustColourLerp(Low, Full, ToFull);
		const FSKKBExhaustColour3 White = { 1.0, 1.0, 1.0 };
		return Heat < 0.5
			? SKKBExhaustColourLerp(Cruise, White, Heat * 2.0)
			: SKKBExhaustColourLerp(White, Burn, Heat * 2.0 - 1.0);
	}

	/** The ui_bar hue wheel (colorState.js's warpPureHue): one channel at full, the other two split around it. */
	FSKKBExhaustColour3 SKKBExhaustColourWarpPureHue(double Hue)
	{
		const auto Channel = [Hue](double Offset)
		{
			return FMath::Min(1.0, FMath::Max(0.0,
				FMath::Abs(SKKBExhaustColourWrap01(Hue + Offset) * 6.0 - 3.0) - 1.0));
		};
		return { Channel(0.0), Channel(2.0 / 3.0), Channel(1.0 / 3.0) };
	}

	/**
	 * colorState.js's warpSlotToLinearRgb in the settled ui_bar mode: the pure hue wheel mixed toward white in linear
	 * by UiScale * Saturation, times Val^2.2. The prototype's hsv saturation argument is unused in this mode.
	 */
	FSKKBExhaustColour3 SKKBExhaustColourWarpSlotToLinearRgb(double Hue01, double UiScale, double Val, double Saturation)
	{
		const FSKKBExhaustColour3 Hue = SKKBExhaustColourWarpPureHue(SKKBExhaustColourWrap01(Hue01));
		const double Mix = SKKBExhaustColourClamp01(UiScale * Saturation);
		const double Value = FMath::Pow(Val, 2.2);
		return {
			(1.0 + (Hue.R - 1.0) * Mix) * Value,
			(1.0 + (Hue.G - 1.0) * Mix) * Value,
			(1.0 + (Hue.B - 1.0) * Mix) * Value
		};
	}
}

FSKKBExhaustColours SKKBExhaustColour::Evaluate(float Throttle, float Burner, float AfterburnerMix, float WarpMix,
	float WarpPhase, const USKKBShipTuning& Tuning)
{
	const double Throttle01 = SKKBExhaustColourClamp01(Throttle);
	const double Burner01 = SKKBExhaustColourClamp01(Burner);
	const double Heat = SKKBExhaustColourClamp01(AfterburnerMix);
	const double WarpMix01 = SKKBExhaustColourClamp01(WarpMix);
	const double WarpPhaseCycles = WarpPhase;
	const double WarpSaturation = Tuning.ExhaustWarpSaturation;

	const FSKKBExhaustColour3 LowCore = SKKBExhaustColourFromLinear(Tuning.ExhaustLowCoreColour);
	const FSKKBExhaustColour3 LowTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustLowTeethColour);
	const FSKKBExhaustColour3 LowDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustLowDeepColour);
	const FSKKBExhaustColour3 FullCore = SKKBExhaustColourFromLinear(Tuning.ExhaustFullCoreColour);
	const FSKKBExhaustColour3 FullTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustFullTeethColour);
	const FSKKBExhaustColour3 FullDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustFullDeepColour);
	const FSKKBExhaustColour3 BurnCore = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerCoreColour);
	const FSKKBExhaustColour3 BurnTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerTeethColour);
	const FSKKBExhaustColour3 BurnDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerDeepColour);

	// The low-to-full break points, with the prototype's 0.02 gap guarded from either side (colorState.js:234-236). The
	// afterburner counts as throttle, so it pulls the family toward full; a drift boost (Burner without Heat) does not.
	const double LowEnd = FMath::Min(static_cast<double>(Tuning.ExhaustLowEndThrottle),
		static_cast<double>(Tuning.ExhaustFullThrottle) - 0.02);
	const double FullEnd = FMath::Max(static_cast<double>(Tuning.ExhaustFullThrottle), LowEnd + 0.02);
	const double ToFull = SKKBExhaustColourClamp01((FMath::Max(Throttle01, Heat) - LowEnd) / (FullEnd - LowEnd));

	const FSKKBExhaustColour3 Core = SKKBExhaustColourFamily(LowCore, FullCore, BurnCore, ToFull, Heat);
	const FSKKBExhaustColour3 Teeth = SKKBExhaustColourFamily(LowTeeth, FullTeeth, BurnTeeth, ToFull, Heat);
	const FSKKBExhaustColour3 Deep = SKKBExhaustColourFamily(LowDeep, FullDeep, BurnDeep, ToFull, Heat);

	// The nozzle tint and the bounce light take the teeth colour, pulled toward the live rainbow in warp.
	FSKKBExhaustColour3 NozzleTint = Teeth;
	if (WarpMix01 > 0.0001)
	{
		const FSKKBExhaustColour3 WarpBlob =
			SKKBExhaustColourWarpSlotToLinearRgb(WarpPhaseCycles, 1.0, 0.95, WarpSaturation);
		NozzleTint = SKKBExhaustColourLerp(NozzleTint, WarpBlob, WarpMix01);
	}

	// The root glow: the core and teeth pulled toward their own rainbow slots (candidateH.js rootGlowColours).
	FSKKBExhaustColour3 RootCore = Core;
	FSKKBExhaustColour3 RootRim = Teeth;
	if (WarpMix01 > 0.0001)
	{
		const FSKKBExhaustColour3 WarpCore =
			SKKBExhaustColourWarpSlotToLinearRgb(WarpPhaseCycles, 0.40, 0.94, WarpSaturation);
		const FSKKBExhaustColour3 WarpRim =
			SKKBExhaustColourWarpSlotToLinearRgb(WarpPhaseCycles + 0.03, 1.0, 0.92, WarpSaturation);
		RootCore = SKKBExhaustColourLerp(RootCore, WarpCore, WarpMix01);
		RootRim = SKKBExhaustColourLerp(RootRim, WarpRim, WarpMix01);
	}

	FSKKBExhaustColours Colours;
	Colours.Core = SKKBExhaustColourToLinear(Core);
	Colours.Teeth = SKKBExhaustColourToLinear(Teeth);
	Colours.Deep = SKKBExhaustColourToLinear(Deep);
	Colours.NozzleTint = SKKBExhaustColourToLinear(NozzleTint);
	Colours.RootCore = SKKBExhaustColourToLinear(RootCore);
	Colours.RootRim = SKKBExhaustColourToLinear(RootRim);

	// The thruster plate's active colour: the nozzle tint toward the core by min(1, level * 0.55), where the level is
	// max(throttle, burner) + 0.35 * burner (ship.js:111-113 with main.js's powerInfo.level).
	const double Level = FMath::Max(Throttle01, Burner01) + 0.35 * Burner01;
	Colours.Thruster = SKKBExhaustColourToLinear(
		SKKBExhaustColourLerp(NozzleTint, Core, FMath::Min(1.0, Level * 0.55)));

	// The bounce light: the nozzle tint toward the core by 0.35 (main.js:716).
	Colours.Light = SKKBExhaustColourToLinear(SKKBExhaustColourLerp(NozzleTint, Core, 0.35));

	// The sparkles: the teeth toward the core by 0.55, each pulled toward its own rainbow slot from a mix of 0.001.
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FSKKBExhaustColour3 Sparkle = SKKBExhaustColourLerp(Teeth, Core, 0.55);
		if (WarpMix01 > 0.001)
		{
			const FSKKBExhaustColour3 WarpSparkle =
				SKKBExhaustColourWarpSlotToLinearRgb(WarpPhaseCycles - Index * 0.17, 1.0, 0.92, WarpSaturation);
			Sparkle = SKKBExhaustColourLerp(Sparkle, WarpSparkle, WarpMix01);
		}
		Colours.Sparkle[Index] = SKKBExhaustColourToLinear(Sparkle);
	}

	return Colours;
}

FLinearColor SKKBExhaustColour::WarpSlot(float Hue, float UiScale, float Val, float Saturation)
{
	return SKKBExhaustColourToLinear(
		SKKBExhaustColourWarpSlotToLinearRgb(Hue, UiScale, Val, Saturation));
}
