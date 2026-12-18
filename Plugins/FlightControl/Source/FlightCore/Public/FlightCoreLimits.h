#pragma once

#include "CoreMinimal.h"

/**
 * Bounds the flight code clamps tuning values to. The ClampMin/ClampMax metadata on the matching
 * FFlightBodyParams and FFlightControlParams properties repeats them as strings (metadata cannot name a
 * constant); each params spec checks that the two agree.
 */
namespace FlightCoreLimits
{
	inline constexpr float MaxDeadzone = 0.95f;
	inline constexpr float MinStickExponent = 0.1f;
	inline constexpr float MinCameraFOV = 10.f;
	inline constexpr float MaxCameraFOV = 170.f;
	/** The afterburner never slows the ship. */
	inline constexpr float MinAfterburnerMultiplier = 1.f;
	/** Ceilings for FFlightControlParams::FreeLookYawLimit and FreeLookPitchLimit: 180 is no limit. */
	inline constexpr float MaxFreeLookYaw = 180.f;
	inline constexpr float MaxFreeLookPitch = 180.f;
	/** Ceiling for FFlightControlParams::MaxPitch: the nose must stop short of vertical. */
	inline constexpr float MaxPitch = 85.f;
	/** Ceiling for FFlightControlParams::MaxVisualRoll: the model banks at most to vertical. */
	inline constexpr float MaxVisualRoll = 90.f;
	/** Ceiling for FFlightControlParams::MaxVisualPitch: the model's extra pitch stays well short of vertical. */
	inline constexpr float MaxVisualPitch = 45.f;
	/** Ceiling for FFlightControlParams::CameraRollMax: the camera banks at most to 45. */
	inline constexpr float MaxCameraRoll = 45.f;
	/** Ceiling for FFlightControlParams::CameraSpeedTiltDeg: the chase camera's speed tilt keeps the ship in view. */
	inline constexpr float MaxCameraSpeedTilt = 30.f;
	/** Charge levels of a drift; the release boost's power is level / DriftChargeLevels. */
	inline constexpr int32 DriftChargeLevels = 3;
	/** Floor for FFlightControlParams::DriftSecondsPerLevel. */
	inline constexpr float MinDriftSecondsPerLevel = 0.05f;
	/** Bounds for FFlightControlParams::DriftAngleDeg. */
	inline constexpr float MinDriftAngle = 5.f;
	inline constexpr float MaxDriftAngle = 60.f;
	/** Floor for FFlightControlParams::DriftSwitchSeconds. */
	inline constexpr float MinDriftSwitchSeconds = 0.1f;
}
