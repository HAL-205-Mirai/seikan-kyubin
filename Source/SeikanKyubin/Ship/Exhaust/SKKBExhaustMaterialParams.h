#pragma once

#include "CoreMinimal.h"

/**
 * The parameter names the exhaust materials expose.
 *
 * The flame component writes these names on the materials' dynamic instances, and SKKB.Ship.Exhaust.Assets
 * checks each material still exposes the ones it is written with. A name that drifts between this header and
 * _tools\SeikanExhaustFx\ue\build_exhaust_materials.py would otherwise only show as a part that never moves.
 */
namespace SKKBExhaustMaterialParams
{
	// M_SKKBExhaustFlame: one value per piece, plus the flame's shared look.
	inline const FName IsCentral(TEXT("IsCentral"));
	inline const FName Seed(TEXT("Seed"));
	inline const FName SkirtIndex(TEXT("SkirtIndex"));
	inline const FName TeethAmp(TEXT("TeethAmp"));
	inline const FName PieceFade(TEXT("PieceFade"));
	inline const FName Intensity(TEXT("Intensity"));
	inline const FName ThickWhiteThresh(TEXT("ThickWhiteThresh"));
	inline const FName EdgeSoftness(TEXT("EdgeSoftness"));
	inline const FName TailOpacity(TEXT("TailOpacity"));
	inline const FName WarpMix(TEXT("WarpMix"));
	inline const FName WarpPhase(TEXT("WarpPhase"));
	inline const FName WarpBandFreq(TEXT("WarpBandFreq"));
	inline const FName WarpSaturation(TEXT("WarpSaturation"));
	inline const FName UnitsToCm(TEXT("UnitsToCm"));
	inline const FName DebugCoverage(TEXT("DebugCoverage"));
	inline const FName AfterburnerMix(TEXT("AfterburnerMix"));
	inline const FName PacketStart(TEXT("PacketStart"));
	inline const FName PacketEnd(TEXT("PacketEnd"));
	inline const FName CoreColour(TEXT("CoreColour"));
	inline const FName TeethColour(TEXT("TeethColour"));
	inline const FName DeepColour(TEXT("DeepColour"));

	// The drift boost's tint (SKKBDriftBoost::FFlameTint). The rainbow's position term comes from UV3, not a parameter.
	inline const FName BoostWeight(TEXT("BoostWeight"));
	inline const FName BoostAge(TEXT("BoostAge"));
	inline const FName BoostLevel(TEXT("BoostLevel"));
	inline const FName BoostHighlight(TEXT("BoostHighlight"));
	inline const FName BoostRedRoot(TEXT("BoostRedRoot"));
	inline const FName BoostRainbowStart(TEXT("BoostRainbowStart"));
	inline const FName BoostBody(TEXT("BoostBody"));
	inline const FName BoostEdge(TEXT("BoostEdge"));
	inline const FName BoostRed(TEXT("BoostRed"));

	// M_SKKBExhaustRootGlow: the throat glow's brightness and its two colours.
	inline const FName Power(TEXT("Power"));
	inline const FName RimColour(TEXT("RimColour"));

	// M_SKKBExhaustNozzleGlow: the billboard's tint and strength.
	inline const FName Strength(TEXT("Strength"));
	inline const FName Colour(TEXT("Colour"));

	// M_SKKBExhaustSparkle: the billboard's tint, opacity and star size within the quad.
	inline const FName Alpha(TEXT("Alpha"));
	inline const FName Size(TEXT("Size"));
}
