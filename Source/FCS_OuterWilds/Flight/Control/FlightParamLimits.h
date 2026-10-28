#pragma once

#include "CoreMinimal.h"

/**
 * Bounds the flight code clamps tuning values to, for every control mode. The ClampMin/ClampMax metadata on
 * the matching FShipFlightParams, FJetControlParams and FDriveControlParams properties repeats them as strings
 * (metadata cannot name a constant); each params spec checks that the two agree.
 */
namespace FlightParamLimits
{
	inline constexpr float MaxDeadzone = 0.95f;
	inline constexpr float MinStickExponent = 0.1f;
	inline constexpr float MinCameraFOV = 10.f;
	inline constexpr float MaxCameraFOV = 170.f;
	/** Floor for FJetControlParams::LevelTopSpeed and CornerSpeed, m/s: both are divided by. */
	inline constexpr float MinReferenceSpeed = 1.f;
	/** The afterburner never slows the ship. */
	inline constexpr float MinAfterburnerMultiplier = 1.f;
	/** Ceiling for FJetControlParams::MinTurnFactor. */
	inline constexpr float MaxTurnFactor = 1.f;
	inline constexpr float MaxFreeLookYaw = 180.f;
	inline constexpr float MaxFreeLookPitch = 89.f;
	/** Ceiling for FDriveControlParams::MaxPitch: the nose must stop short of vertical, where flat turns lose their meaning. */
	inline constexpr float MaxDrivePitch = 85.f;
}
