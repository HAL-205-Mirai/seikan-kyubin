#include "UI/Input/SKKBPadState.h"

#include "FlightBodyParams.h"
#include "FlightCoreMath.h"

namespace
{
	const FFlightBodyParams ShipDefaults;

	bool ToPadKey(const FKey& Key, ESKKBPadKey& OutPadKey)
	{
		if (Key == EKeys::Gamepad_LeftThumbstick) { OutPadKey = ESKKBPadKey::LS; return true; }
		if (Key == EKeys::Gamepad_RightThumbstick) { OutPadKey = ESKKBPadKey::RS; return true; }
		if (Key == EKeys::Gamepad_RightTrigger) { OutPadKey = ESKKBPadKey::RT; return true; }
		if (Key == EKeys::Gamepad_FaceButton_Right) { OutPadKey = ESKKBPadKey::B; return true; }
		if (Key == EKeys::Gamepad_FaceButton_Bottom) { OutPadKey = ESKKBPadKey::A; return true; }
		if (Key == EKeys::Gamepad_LeftShoulder) { OutPadKey = ESKKBPadKey::LB; return true; }
		if (Key == EKeys::Gamepad_RightShoulder) { OutPadKey = ESKKBPadKey::RB; return true; }
		return false;
	}
}

void FSKKBPadState::ReportButton(const FKey& Key, bool bDown)
{
	ESKKBPadKey PadKey;
	if (ToPadKey(Key, PadKey))
	{
		bHeld[static_cast<int32>(PadKey)] = bDown;
	}
}

void FSKKBPadState::ReportAxis(const FKey& Key, float Value)
{
	if (Key == EKeys::Gamepad_LeftX) { LeftRaw.X = Value; }
	else if (Key == EKeys::Gamepad_LeftY) { LeftRaw.Y = Value; }
	else if (Key == EKeys::Gamepad_RightX) { RightRaw.X = Value; }
	else if (Key == EKeys::Gamepad_RightY) { RightRaw.Y = Value; }
	else if (Key == EKeys::Gamepad_RightTriggerAxis) { TriggerAxis = Value; }
}

FVector2D FSKKBPadState::GetStick(ESKKBPadKey PadKey) const
{
	if (PadKey != ESKKBPadKey::LS && PadKey != ESKKBPadKey::RS)
	{
		return FVector2D::ZeroVector;
	}
	const FVector2D& Raw = PadKey == ESKKBPadKey::LS ? LeftRaw : RightRaw;
	FVector2D Shaped = FlightCoreMath::ShapeStick(Raw, ShipDefaults.StickDeadzone, 1.f);
	Shaped.Y = -Shaped.Y;
	return Shaped;
}

bool FSKKBPadState::IsActive(ESKKBPadKey PadKey) const
{
	if (bHeld[static_cast<int32>(PadKey)])
	{
		return true;
	}
	if (PadKey == ESKKBPadKey::RT)
	{
		return TriggerAxis > ShipDefaults.TriggerDeadzone;
	}
	return !GetStick(PadKey).IsZero();
}

void FSKKBPadState::Reset()
{
	*this = FSKKBPadState();
}
