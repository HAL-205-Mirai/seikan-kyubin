#pragma once

#include "CoreMinimal.h"

/**
 * The tileable 3D noise the separator clouds are shaped from. Both volumes hold Size^3 values of 0 to 255, indexed
 * (Z * Size + Y) * Size + X, and repeat seamlessly along every axis.
 */
namespace SeparatorFogNoise
{
	constexpr int32 VolumeSize = 48;
	constexpr uint32 VolumeSeed = 0x5eaf09;

	/** Three octaves of smoothstep-interpolated random lattices: soft billows. */
	SEIKANKYUBIN_API TArray<uint8> BuildValueVolume(int32 Size, uint32 Seed);

	/** Inverted Worley noise over three octaves: highest at each feature point. With the value noise it gives round puffs. */
	SEIKANKYUBIN_API TArray<uint8> BuildWorleyVolume(int32 Size, uint32 Seed);
}
