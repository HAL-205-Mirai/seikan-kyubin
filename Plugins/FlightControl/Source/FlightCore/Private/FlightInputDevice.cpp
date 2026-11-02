#include "FlightInputDevice.h"

EFlightInputDevice FlightInputDevice::Update(EFlightInputDevice Current, const FKey& Key, float Amount)
{
	if (!Key.IsValid() || Key.IsTouch() || Key.IsGesture())
	{
		return Current;
	}
	const bool bGamepad = Key.IsGamepadKey();
	if (Key.IsAnalog() && FMath::Abs(Amount) < (bGamepad ? StickThreshold : MouseThreshold))
	{
		return Current;
	}
	return bGamepad ? EFlightInputDevice::Gamepad : EFlightInputDevice::KeyboardMouse;
}
