#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "FlightInputDevice.generated.h"

/** Which device the player used last. */
UENUM(BlueprintType)
enum class EFlightInputDevice : uint8
{
	KeyboardMouse,
	Gamepad
};

/** Which device the player used last, for the key overlay. Small stick and mouse motion does not count. */
namespace FlightInputDevice
{
	/** Stick or trigger deflection (0..1) that counts as using the gamepad; resting sticks stay below it. */
	inline constexpr float StickThreshold = 0.25f;

	/** Mouse movement in one event (pixels) that counts as using the mouse; a nudged desk stays below it. */
	inline constexpr float MouseThreshold = 3.f;

	/**
	 * The device after one input event: Key with Amount (the axis value for an axis, ignored for a button).
	 * Invalid keys, touch and gestures keep Current.
	 */
	FLIGHTCORE_API EFlightInputDevice Update(EFlightInputDevice Current, const FKey& Key, float Amount);
}
