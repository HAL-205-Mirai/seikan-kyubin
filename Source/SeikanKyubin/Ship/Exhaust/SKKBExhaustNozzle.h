#pragma once

#include "CoreMinimal.h"

/**
 * The scout's exhaust nozzle, in prototype units (PORTING-H.md section 1): the raw GLB's metres, before the prototype
 * scales the hull. On a ship scaled to ModelRadiusM, a prototype length becomes UnitsToCm(ModelRadiusM) centimetres.
 */
namespace SKKBExhaustNozzle
{
	/** The model radius the attach point's offset and UnitsToCmAtMeasured were measured at. */
	inline constexpr float MeasuredAtModelRadiusM = 2.6f;

	/**
	 * Centimetres per prototype unit on a model at MeasuredAtModelRadiusM, measured from the hull mesh: the M_Thruster
	 * plate's diameter in the ship's frame divided by ProtoPlateDiameter (SKKB.Ship.Exhaust.Nozzle).
	 */
	inline constexpr float UnitsToCmAtMeasured = 25.66146f;

	/** The recessed M_Thruster plate's diameter, prototype units (PORTING-H.md section 1). */
	inline constexpr float ProtoPlateDiameter = 1.37f;

	/** The recessed plate's distance ahead of the outer exit lip: plateZ - exitZ, prototype units. */
	inline constexpr float ProtoPlateToExit = 0.26f;

	/** The outer exit lip's radius, prototype units. */
	inline constexpr float ProtoOuterExitRadius = 1.06f;

	/** The inner exit's diameter, prototype units. */
	inline constexpr float ProtoInnerExitDiameter = 1.65f;

	/** cm per prototype unit for a model scaled to ModelRadiusM (the hull scales with it). */
	SEIKANKYUBIN_API float UnitsToCm(float ModelRadiusM);
}
