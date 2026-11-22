#pragma once

#include "CoreMinimal.h"

/**
 * What ASeparatorFogArea writes into its material and what Shaders/FogArea.ush hard-codes. A material instance that
 * lacks a name is not an error at run time, so SKKB.SeparatorFog.Material checks M_FogArea and FogArea.ush against these.
 */
namespace FogAreaMaterialContract
{
	/** Every fog area material is a material instance made from this material. */
	inline constexpr const TCHAR* ParentMaterialPath = TEXT("/Game/World/SeparatorFog/M_FogArea.M_FogArea");
	inline constexpr const TCHAR* ShaderPath = TEXT("Shaders/FogArea.ush");

	/** FogAreaMaxCorridors in the shader: three parameters for each. */
	inline constexpr int32 MaxCorridors = 2;
	/** FogAreaNoiseCells in the shader: cells along one tile in the lowest octave of the noise volume, so one cell is one cloud mass. */
	inline constexpr double NoiseCells = 4.0;

	inline constexpr const TCHAR* DensityPerCm = TEXT("DensityPerCm");
	inline constexpr const TCHAR* EdgeFadeCm = TEXT("EdgeFadeCm");
	/** Read from the material instance and written back into the area's own material, lowered while the ship is far. */
	inline constexpr const TCHAR* MaxSteps = TEXT("MaxSteps");
	/** Read from the material instance and written back into the area's own material, tinted by the nearest skies. */
	inline constexpr const TCHAR* SkyTintAmount = TEXT("SkyTintAmount");
	inline constexpr const TCHAR* CoreColor = TEXT("CoreColor");
	inline constexpr const TCHAR* EdgeColor = TEXT("EdgeColor");
	inline constexpr const TCHAR* EdgeColorB = TEXT("EdgeColorB");

	inline constexpr const TCHAR* FlowSettings = TEXT("FlowSettings");
	inline constexpr const TCHAR* FlowSwirl = TEXT("FlowSwirl");
	inline constexpr const TCHAR* ExtentShape = TEXT("ExtentShape");
	inline constexpr const TCHAR* OriginSeed = TEXT("OriginSeed");
	inline constexpr const TCHAR* AxisXRing = TEXT("AxisXRing");
	inline constexpr const TCHAR* AxisYTube = TEXT("AxisYTube");
	inline constexpr const TCHAR* StarA = TEXT("StarA");
	inline constexpr const TCHAR* StarB = TEXT("StarB");
	inline constexpr const TCHAR* FlowWindow = TEXT("FlowWindow");
	inline constexpr const TCHAR* ShipLight = TEXT("ShipLight");
	inline constexpr const TCHAR* ShipLightAim = TEXT("ShipLightAim");
	inline constexpr const TCHAR* ShipLightColor = TEXT("ShipLightColor");
	/** Start relative to the area, tube radius. */
	inline constexpr const TCHAR* CorridorStart[MaxCorridors] = { TEXT("CorridorA0"), TEXT("CorridorA1") };
	/** End relative to the area, gate radius. */
	inline constexpr const TCHAR* CorridorEnd[MaxCorridors] = { TEXT("CorridorB0"), TEXT("CorridorB1") };
	/** Funnel length, flare power, 1 when the corridor is in use. */
	inline constexpr const TCHAR* CorridorFunnel[MaxCorridors] = { TEXT("CorridorF0"), TEXT("CorridorF1") };
	/** Margin, rim width, rim pile, ragged. */
	inline constexpr const TCHAR* CorridorClear = TEXT("CorridorClear");

	inline constexpr const TCHAR* Noise = TEXT("Noise");
	inline constexpr const TCHAR* Flow = TEXT("Flow");

	inline constexpr const TCHAR* ScalarNames[] = { DensityPerCm, EdgeFadeCm, MaxSteps, SkyTintAmount };
	inline constexpr const TCHAR* VectorNames[] = { CoreColor, EdgeColor, EdgeColorB, FlowSettings, FlowSwirl, ExtentShape, OriginSeed, AxisXRing, AxisYTube, StarA, StarB,
		FlowWindow, ShipLight, ShipLightAim, ShipLightColor, CorridorStart[0], CorridorStart[1], CorridorEnd[0], CorridorEnd[1],
		CorridorFunnel[0], CorridorFunnel[1], CorridorClear };
	inline constexpr const TCHAR* TextureNames[] = { Noise, Flow };
}
