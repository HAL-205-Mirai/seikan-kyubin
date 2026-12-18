#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenParams.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/UObjectGlobals.h"

/**
 * A transient USKKBShipTuning carrying the prototype's exhaust numbers (Candidate H) for a test: every Exhaust* field
 * that has a golden counterpart is set from the SKKBExhaustGolden parameters, and the colours from their sRGB bytes
 * with alpha 255. The fields without a golden counterpart (the warp's minimum speed, the thruster's own brightness
 * and the light) keep the class defaults, as do all the other tuning fields, so a test only changes what it asserts.
 *
 * The golden headers are the generated export of the prototype's params.js; this helper is the only place the tests
 * get prototype values from, so a change to the export moves every test at once instead of hiding in one. The tuning
 * is transient (NewObject with the transient package), never an asset, and needs no cleanup in the calling test.
 */
inline USKKBShipTuning* MakeSKKBExhaustProtoTuning()
{
	USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();

	// The ramps (PORTING section 9): the throttle's rise and fall, then the burner and warp fades.
	Tuning->ExhaustThrottleRiseRate = static_cast<float>(SKKBExhaustGolden::RiseRate);
	Tuning->ExhaustThrottleFallRate = static_cast<float>(SKKBExhaustGolden::FallRate);
	Tuning->ExhaustBurnerRampS = static_cast<float>(SKKBExhaustGolden::BurnerRampSec);
	Tuning->ExhaustWarpFadeS = static_cast<float>(SKKBExhaustGolden::WarpFadeSec);
	Tuning->ExhaustWarpCycleS = static_cast<float>(SKKBExhaustGolden::WarpCycleSec);
	Tuning->ExhaustRerollHz = static_cast<float>(SKKBExhaustGolden::RerollHz);

	// The shape: the central and burner multipliers, the flare, the thicknesses and the tooth rules.
	Tuning->ExhaustLengthFull = static_cast<float>(SKKBExhaustGolden::LengthFull);
	Tuning->ExhaustCentralLenMult = static_cast<float>(SKKBExhaustGolden::CentralLenMult);
	Tuning->ExhaustBurnerLenMult = static_cast<float>(SKKBExhaustGolden::BurnerLenMult);
	Tuning->ExhaustBurnerFlareMult = static_cast<float>(SKKBExhaustGolden::BurnerFlareMult);
	Tuning->ExhaustFlareSlope = static_cast<float>(SKKBExhaustGolden::FlareSlope);
	Tuning->ExhaustRootThick = static_cast<float>(SKKBExhaustGolden::RootThick);
	Tuning->ExhaustMinTipThick = static_cast<float>(SKKBExhaustGolden::MinTipThick);
	Tuning->ExhaustShortFrac = static_cast<float>(SKKBExhaustGolden::ShortFrac);
	Tuning->ExhaustMidFrac = static_cast<float>(SKKBExhaustGolden::MidFrac);
	Tuning->ExhaustSpikeBoost = static_cast<float>(SKKBExhaustGolden::SpikeBoost);
	Tuning->ExhaustThickWhiteThresh = static_cast<float>(SKKBExhaustGolden::ThickWhiteThresh);
	Tuning->ExhaustTeethAmp = static_cast<float>(SKKBExhaustGolden::TeethAmp);
	Tuning->ExhaustEdgeSoftness = static_cast<float>(SKKBExhaustGolden::EdgeSoftness);
	Tuning->ExhaustTailOpacity = static_cast<float>(SKKBExhaustGolden::TailOpacity);
	Tuning->ExhaustIntensity = static_cast<float>(SKKBExhaustGolden::Intensity);
	Tuning->ExhaustRootGlow = static_cast<float>(SKKBExhaustGolden::RootGlow);
	Tuning->bExhaustBurnerSparkles = SKKBExhaustGolden::BurnerSparkles;

	// The colour state: the low/full throttle break points and the warp's spatial frequency and saturation.
	Tuning->ExhaustLowEndThrottle = static_cast<float>(SKKBExhaustGolden::LowEndThrottle);
	Tuning->ExhaustFullThrottle = static_cast<float>(SKKBExhaustGolden::FullThrottle);
	Tuning->ExhaustWarpBandFreq = static_cast<float>(SKKBExhaustGolden::WarpBandFreq);
	Tuning->ExhaustWarpSaturation = static_cast<float>(SKKBExhaustGolden::WarpUiSat);

	// The settled colour families and the thruster's rest colour, from the prototype's sRGB bytes with alpha 255.
	const auto FromBytes = [](const SKKBExhaustGolden::FSrgb& Srgb)
	{
		return FLinearColor(FColor(Srgb.R, Srgb.G, Srgb.B, 255));
	};
	Tuning->ExhaustLowCoreColour = FromBytes(SKKBExhaustGolden::LowCore);
	Tuning->ExhaustLowTeethColour = FromBytes(SKKBExhaustGolden::LowTeeth);
	Tuning->ExhaustLowDeepColour = FromBytes(SKKBExhaustGolden::LowDeep);
	Tuning->ExhaustFullCoreColour = FromBytes(SKKBExhaustGolden::FullCore);
	Tuning->ExhaustFullTeethColour = FromBytes(SKKBExhaustGolden::FullTeeth);
	Tuning->ExhaustFullDeepColour = FromBytes(SKKBExhaustGolden::FullDeep);
	Tuning->ExhaustBurnerCoreColour = FromBytes(SKKBExhaustGolden::BurnCore);
	Tuning->ExhaustBurnerTeethColour = FromBytes(SKKBExhaustGolden::BurnTeeth);
	Tuning->ExhaustBurnerDeepColour = FromBytes(SKKBExhaustGolden::BurnDeep);
	Tuning->ExhaustThrusterIdleColour = FromBytes(SKKBExhaustGolden::ThrusterIdle);

	// The nozzle glow: the prototype's wash strength and radius. The light, and the thruster's idle and burner
	// brightness, have no golden counterpart and keep the class defaults.
	Tuning->ExhaustNozzleGlowStrength = static_cast<float>(SKKBExhaustGolden::WashStrength);
	Tuning->ExhaustNozzleGlowRadius = static_cast<float>(SKKBExhaustGolden::NozzleGlowRadius);

	return Tuning;
}

#endif // WITH_DEV_AUTOMATION_TESTS
