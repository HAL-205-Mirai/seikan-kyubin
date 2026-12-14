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

	/** Bjorn Ottosson's linear-sRGB to OKLab (colorState.js's linearRgbToOklab). */
	FSKKBExhaustColour3 SKKBExhaustColourLinearRgbToOklab(const FSKKBExhaustColour3& Colour)
	{
		const double L = 0.4122214708 * Colour.R + 0.5363325363 * Colour.G + 0.0514459929 * Colour.B;
		const double M = 0.2119034982 * Colour.R + 0.6806995451 * Colour.G + 0.1073969566 * Colour.B;
		const double S = 0.0883024619 * Colour.R + 0.2817188376 * Colour.G + 0.6299787005 * Colour.B;

		const double LRoot = FMath::Pow(FMath::Max(0.0, L), 1.0 / 3.0);
		const double MRoot = FMath::Pow(FMath::Max(0.0, M), 1.0 / 3.0);
		const double SRoot = FMath::Pow(FMath::Max(0.0, S), 1.0 / 3.0);

		return {
			0.2104542553 * LRoot + 0.7936177850 * MRoot - 0.0040720468 * SRoot,
			1.9779984951 * LRoot - 2.4285922050 * MRoot + 0.4505937099 * SRoot,
			0.0259040371 * LRoot + 0.7827717662 * MRoot - 0.8086757660 * SRoot
		};
	}

	/** OKLab to linear-sRGB, clamped per channel (colorState.js's oklabToLinearRgb). */
	FSKKBExhaustColour3 SKKBExhaustColourOklabToLinearRgb(double LabL, double LabA, double LabB)
	{
		const double LRoot = LabL + 0.3963377774 * LabA + 0.2158037573 * LabB;
		const double MRoot = LabL - 0.1055613458 * LabA - 0.0638541728 * LabB;
		const double SRoot = LabL - 0.0894841775 * LabA - 1.2914855480 * LabB;

		const double LCube = LRoot * LRoot * LRoot;
		const double MCube = MRoot * MRoot * MRoot;
		const double SCube = SRoot * SRoot * SRoot;

		return {
			SKKBExhaustColourClamp01(4.0767416621 * LCube - 3.3077115913 * MCube + 0.2309699292 * SCube),
			SKKBExhaustColourClamp01(-1.2684380046 * LCube + 2.6097574011 * MCube - 0.3413193965 * SCube),
			SKKBExhaustColourClamp01(-0.0041960863 * LCube - 0.7034186147 * MCube + 1.7076147010 * SCube)
		};
	}

	/**
	 * OKLCh interpolation along the shorter hue arc, with a bell-shaped chroma boost at the middle of the blend
	 * (colorState.js's mixOklchShort).
	 */
	FSKKBExhaustColour3 SKKBExhaustColourMixOklchShort(const FSKKBExhaustColour3& From, const FSKKBExhaustColour3& To,
		double T, double ChromaBoost)
	{
		const FSKKBExhaustColour3 LabFrom = SKKBExhaustColourLinearRgbToOklab(From);
		const FSKKBExhaustColour3 LabTo = SKKBExhaustColourLinearRgbToOklab(To);

		const double ChromaFrom = FMath::Sqrt(LabFrom.G * LabFrom.G + LabFrom.B * LabFrom.B);
		double HueFrom = FMath::Atan2(LabFrom.B, LabFrom.G);
		if (HueFrom < 0.0)
		{
			HueFrom += UE_DOUBLE_TWO_PI;
		}
		const double ChromaTo = FMath::Sqrt(LabTo.G * LabTo.G + LabTo.B * LabTo.B);
		double HueTo = FMath::Atan2(LabTo.B, LabTo.G);
		if (HueTo < 0.0)
		{
			HueTo += UE_DOUBLE_TWO_PI;
		}

		double HueDelta = HueTo - HueFrom;
		if (HueDelta > UE_DOUBLE_PI)
		{
			HueDelta -= UE_DOUBLE_TWO_PI;
		}
		if (HueDelta < -UE_DOUBLE_PI)
		{
			HueDelta += UE_DOUBLE_TWO_PI;
		}

		const double LabL = LabFrom.R + (LabTo.R - LabFrom.R) * T;
		const double Bell = 4.0 * T * (1.0 - T);
		const double Chroma = (ChromaFrom + (ChromaTo - ChromaFrom) * T) * (1.0 + (ChromaBoost - 1.0) * Bell);
		const double Hue = HueFrom + HueDelta * T;
		return SKKBExhaustColourOklabToLinearRgb(LabL, Chroma * FMath::Cos(Hue), Chroma * FMath::Sin(Hue));
	}

	/**
	 * The bright_core midpoint path: OKLab interpolation with the lightness lifted and a luminous pale-gold cast easing
	 * in at the middle of the blend (colorState.js's mixBrightCore).
	 */
	FSKKBExhaustColour3 SKKBExhaustColourMixBrightCore(const FSKKBExhaustColour3& From, const FSKKBExhaustColour3& To,
		double T, bool bIsCore)
	{
		const FSKKBExhaustColour3 LabFrom = SKKBExhaustColourLinearRgbToOklab(From);
		const FSKKBExhaustColour3 LabTo = SKKBExhaustColourLinearRgbToOklab(To);
		const double Bell = 4.0 * T * (1.0 - T);
		double LabL = LabFrom.R + (LabTo.R - LabFrom.R) * T;
		double LabA = LabFrom.G + (LabTo.G - LabFrom.G) * T;
		double LabB = LabFrom.B + (LabTo.B - LabFrom.B) * T;

		if (bIsCore)
		{
			// A subtle pearl-gold lift in the middle; the weakest channel stays off pure white.
			LabL = FMath::Min(0.935, LabL + 0.045 * Bell);
			LabB += 0.032 * Bell;
			LabA *= (1.0 - 0.35 * Bell);
		}
		else
		{
			// The teeth lift toward a pale-gold shimmer while staying clearly below the core.
			LabL = FMath::Min(0.86, LabL + 0.095 * Bell);
			LabB += 0.045 * Bell;
			LabA *= (1.0 - 0.15 * Bell);
		}
		return SKKBExhaustColourOklabToLinearRgb(LabL, LabA, LabB);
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

FSKKBExhaustColours SKKBExhaustColour::Evaluate(float Throttle, float Burner, float WarpMix, float WarpPhase,
	const USKKBShipTuning& Tuning)
{
	const double Throttle01 = SKKBExhaustColourClamp01(Throttle);
	const double Burner01 = SKKBExhaustColourClamp01(Burner);
	const double WarpMix01 = SKKBExhaustColourClamp01(WarpMix);
	const double WarpPhaseCycles = WarpPhase;
	const double WarpSaturation = Tuning.ExhaustWarpSaturation;

	// The three settled families (src/params.js hLow*/hFull*/hBurn*), linear since the tuning was built.
	const FSKKBExhaustColour3 LowCore = SKKBExhaustColourFromLinear(Tuning.ExhaustLowCoreColour);
	const FSKKBExhaustColour3 LowTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustLowTeethColour);
	const FSKKBExhaustColour3 LowDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustLowDeepColour);
	const FSKKBExhaustColour3 FullCore = SKKBExhaustColourFromLinear(Tuning.ExhaustFullCoreColour);
	const FSKKBExhaustColour3 FullTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustFullTeethColour);
	const FSKKBExhaustColour3 FullDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustFullDeepColour);
	const FSKKBExhaustColour3 BurnCore = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerCoreColour);
	const FSKKBExhaustColour3 BurnTeeth = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerTeethColour);
	const FSKKBExhaustColour3 BurnDeep = SKKBExhaustColourFromLinear(Tuning.ExhaustBurnerDeepColour);

	// The low-to-full break points, with the prototype's 0.02 gap guarded from either side (colorState.js:234-236). A
	// burner at throttle 0 counts as throttle, so a boost pulls the family toward full.
	const double EffectiveThrottle = FMath::Max(Throttle01, Burner01);
	const double LowEnd = FMath::Min(static_cast<double>(Tuning.ExhaustLowEndThrottle),
		static_cast<double>(Tuning.ExhaustFullThrottle) - 0.02);
	const double FullEnd = FMath::Max(static_cast<double>(Tuning.ExhaustFullThrottle), LowEnd + 0.02);
	const double LowToFull = SKKBExhaustColourClamp01((EffectiveThrottle - LowEnd) / (FullEnd - LowEnd));

	FSKKBExhaustColour3 MidCore;
	FSKKBExhaustColour3 MidTeeth;
	FSKKBExhaustColour3 MidDeep;
	if (LowToFull <= 0.0001)
	{
		MidCore = LowCore;
		MidTeeth = LowTeeth;
		MidDeep = LowDeep;
	}
	else if (LowToFull >= 0.9999)
	{
		MidCore = FullCore;
		MidTeeth = FullTeeth;
		MidDeep = FullDeep;
	}
	else
	{
		// The settled 'bright_core' path (params hColorPath). The prototype's 'oklab' and 'hue_green' values are not
		// exported, so only the settled path is ported.
		MidCore = SKKBExhaustColourMixBrightCore(LowCore, FullCore, LowToFull, true);
		MidTeeth = SKKBExhaustColourMixBrightCore(LowTeeth, FullTeeth, LowToFull, false);
		MidDeep = SKKBExhaustColourMixBrightCore(LowDeep, FullDeep, LowToFull, false);
	}

	// Full (yellow-orange) to burner (red-orange) on the shorter OKLCh hue arc.
	FSKKBExhaustColour3 Core;
	FSKKBExhaustColour3 Teeth;
	FSKKBExhaustColour3 Deep;
	if (Burner01 <= 0.0001)
	{
		Core = MidCore;
		Teeth = MidTeeth;
		Deep = MidDeep;
	}
	else if (Burner01 >= 0.9999)
	{
		Core = BurnCore;
		Teeth = BurnTeeth;
		Deep = BurnDeep;
	}
	else
	{
		Core = SKKBExhaustColourMixOklchShort(MidCore, BurnCore, Burner01, 1.02);
		Teeth = SKKBExhaustColourMixOklchShort(MidTeeth, BurnTeeth, Burner01, 1.04);
		Deep = SKKBExhaustColourMixOklchShort(MidDeep, BurnDeep, Burner01, 1.04);
	}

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
