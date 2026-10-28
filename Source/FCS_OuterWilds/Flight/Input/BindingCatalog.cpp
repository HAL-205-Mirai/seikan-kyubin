#include "Flight/Input/BindingCatalog.h"

namespace
{
	FBindingCell Rebindable(const TCHAR* Mapping)
	{
		return FBindingCell{ FName(Mapping), FKey() };
	}

	FBindingCell Fixed(const FKey& Key)
	{
		return FBindingCell{ NAME_None, Key };
	}
}

TConstArrayView<FBindingEntry> BindingCatalog::Entries()
{
	constexpr EShipControlMode OW = EShipControlMode::OuterWilds;
	constexpr EShipControlMode Jet = EShipControlMode::Jet;
	constexpr EShipControlMode Drive = EShipControlMode::Drive;
	constexpr EBindingDevice KBM = EBindingDevice::KeyboardMouse;
	constexpr EBindingDevice Pad = EBindingDevice::Gamepad;
	// The names are the PlayerMappableKeySettings names Scripts/Editor/Setup/setup_input_assets.py writes (checked by
	// FCS.Flight.Input.BindingAssets); the default keys are those mappings' keys.
	static const FBindingEntry Table[] = {
		{ TEXT("OW_Forward_KBM"), OW, KBM, EFlightText::Forward, EKeys::W },
		{ TEXT("OW_Back_KBM"), OW, KBM, EFlightText::Back, EKeys::S },
		{ TEXT("OW_Left_KBM"), OW, KBM, EFlightText::Left, EKeys::A },
		{ TEXT("OW_Right_KBM"), OW, KBM, EFlightText::Right, EKeys::D },
		{ TEXT("OW_Up_KBM"), OW, KBM, EFlightText::Up, EKeys::LeftAlt },
		{ TEXT("OW_Down_KBM"), OW, KBM, EFlightText::Down, EKeys::LeftControl },
		{ TEXT("OW_AutoLevel_KBM"), OW, KBM, EFlightText::AutoLevel, EKeys::R },
		{ TEXT("OW_Brake_KBM"), OW, KBM, EFlightText::BrakeHold, EKeys::F },
		{ TEXT("OW_Gravity_KBM"), OW, KBM, EFlightText::Gravity, EKeys::G },
		{ TEXT("OW_Respawn_KBM"), OW, KBM, EFlightText::RespawnHold, EKeys::BackSpace },
		{ TEXT("OW_Up_Pad"), OW, Pad, EFlightText::Up, EKeys::Gamepad_RightTriggerAxis },
		{ TEXT("OW_Down_Pad"), OW, Pad, EFlightText::Down, EKeys::Gamepad_LeftTriggerAxis },
		{ TEXT("OW_AutoLevel_Pad"), OW, Pad, EFlightText::AutoLevel, EKeys::Gamepad_FaceButton_Top },
		{ TEXT("OW_Brake_Pad"), OW, Pad, EFlightText::BrakeHold, EKeys::Gamepad_FaceButton_Left },
		{ TEXT("OW_Gravity_Pad"), OW, Pad, EFlightText::Gravity, EKeys::Gamepad_Special_Left },
		{ TEXT("OW_Respawn_Pad"), OW, Pad, EFlightText::RespawnHold, EKeys::Gamepad_DPad_Down },
		{ TEXT("Jet_PitchDown_KBM"), Jet, KBM, EFlightText::NoseDown, EKeys::W },
		{ TEXT("Jet_PitchUp_KBM"), Jet, KBM, EFlightText::NoseUp, EKeys::S },
		{ TEXT("Jet_RollLeft_KBM"), Jet, KBM, EFlightText::RollLeft, EKeys::A },
		{ TEXT("Jet_RollRight_KBM"), Jet, KBM, EFlightText::RollRight, EKeys::D },
		{ TEXT("Jet_YawLeft_KBM"), Jet, KBM, EFlightText::YawLeft, EKeys::C },
		{ TEXT("Jet_YawRight_KBM"), Jet, KBM, EFlightText::YawRight, EKeys::E },
		{ TEXT("Jet_ThrottleUp_KBM"), Jet, KBM, EFlightText::ThrottleUp, EKeys::LeftShift },
		{ TEXT("Jet_ThrottleDown_KBM"), Jet, KBM, EFlightText::ThrottleDown, EKeys::LeftControl },
		{ TEXT("Jet_Afterburner_KBM"), Jet, KBM, EFlightText::Afterburner, EKeys::LeftAlt },
		{ TEXT("Jet_AutoLevel_KBM"), Jet, KBM, EFlightText::AutoLevel, EKeys::R },
		{ TEXT("Jet_FreeLook_KBM"), Jet, KBM, EFlightText::FreeLook, EKeys::RightMouseButton },
		{ TEXT("Jet_Gravity_KBM"), Jet, KBM, EFlightText::Gravity, EKeys::G },
		{ TEXT("Jet_Respawn_KBM"), Jet, KBM, EFlightText::RespawnHold, EKeys::BackSpace },
		{ TEXT("Jet_YawLeft_Pad"), Jet, Pad, EFlightText::YawLeft, EKeys::Gamepad_LeftShoulder },
		{ TEXT("Jet_YawRight_Pad"), Jet, Pad, EFlightText::YawRight, EKeys::Gamepad_RightShoulder },
		{ TEXT("Jet_ThrottleUp_Pad"), Jet, Pad, EFlightText::ThrottleUp, EKeys::Gamepad_RightTriggerAxis },
		{ TEXT("Jet_ThrottleDown_Pad"), Jet, Pad, EFlightText::ThrottleDown, EKeys::Gamepad_LeftTriggerAxis },
		{ TEXT("Jet_Afterburner_Pad"), Jet, Pad, EFlightText::Afterburner, EKeys::Gamepad_FaceButton_Bottom },
		{ TEXT("Jet_AutoLevel_Pad"), Jet, Pad, EFlightText::AutoLevel, EKeys::Gamepad_FaceButton_Top },
		{ TEXT("Jet_Gravity_Pad"), Jet, Pad, EFlightText::Gravity, EKeys::Gamepad_Special_Left },
		{ TEXT("Jet_Respawn_Pad"), Jet, Pad, EFlightText::RespawnHold, EKeys::Gamepad_DPad_Down },
		{ TEXT("Drive_Forward_KBM"), Drive, KBM, EFlightText::Forward, EKeys::W },
		{ TEXT("Drive_Back_KBM"), Drive, KBM, EFlightText::Back, EKeys::S },
		{ TEXT("Drive_TurnLeft_KBM"), Drive, KBM, EFlightText::TurnLeft, EKeys::A },
		{ TEXT("Drive_TurnRight_KBM"), Drive, KBM, EFlightText::TurnRight, EKeys::D },
		{ TEXT("Drive_ThrottleUp_KBM"), Drive, KBM, EFlightText::ThrottleUp, EKeys::LeftShift },
		{ TEXT("Drive_ThrottleDown_KBM"), Drive, KBM, EFlightText::ThrottleDown, EKeys::LeftControl },
		{ TEXT("Drive_Afterburner_KBM"), Drive, KBM, EFlightText::Afterburner, EKeys::LeftAlt },
		{ TEXT("Drive_Gravity_KBM"), Drive, KBM, EFlightText::Gravity, EKeys::G },
		{ TEXT("Drive_Respawn_KBM"), Drive, KBM, EFlightText::RespawnHold, EKeys::BackSpace },
		{ TEXT("Drive_ThrottleUp_Pad"), Drive, Pad, EFlightText::ThrottleUp, EKeys::Gamepad_RightTriggerAxis },
		{ TEXT("Drive_ThrottleDown_Pad"), Drive, Pad, EFlightText::ThrottleDown, EKeys::Gamepad_LeftTriggerAxis },
		{ TEXT("Drive_Afterburner_Pad"), Drive, Pad, EFlightText::Afterburner, EKeys::Gamepad_FaceButton_Bottom },
		{ TEXT("Drive_Gravity_Pad"), Drive, Pad, EFlightText::Gravity, EKeys::Gamepad_Special_Left },
		{ TEXT("Drive_Respawn_Pad"), Drive, Pad, EFlightText::RespawnHold, EKeys::Gamepad_DPad_Down },
	};
	return Table;
}

const FBindingEntry* BindingCatalog::Find(FName Name)
{
	for (const FBindingEntry& Entry : Entries())
	{
		if (Entry.Name == Name)
		{
			return &Entry;
		}
	}
	return nullptr;
}

TMap<FName, FKey> BindingCatalog::DefaultKeys()
{
	TMap<FName, FKey> Keys;
	for (const FBindingEntry& Entry : Entries())
	{
		Keys.Add(Entry.Name, Entry.DefaultKey);
	}
	return Keys;
}

TArray<FBindingMenuRow> BindingCatalog::MenuRows(EShipControlMode Mode)
{
	const FBindingCell LeftStick = Fixed(EKeys::Gamepad_Left2D);
	const FBindingCell RightStick = Fixed(EKeys::Gamepad_Right2D);
	const FBindingCell Mouse = Fixed(EKeys::Mouse2D);
	if (Mode == EShipControlMode::Jet)
	{
		return {
			{ EFlightText::NoseDown, Rebindable(TEXT("Jet_PitchDown_KBM")), LeftStick },
			{ EFlightText::NoseUp, Rebindable(TEXT("Jet_PitchUp_KBM")), LeftStick },
			{ EFlightText::RollLeft, Rebindable(TEXT("Jet_RollLeft_KBM")), LeftStick },
			{ EFlightText::RollRight, Rebindable(TEXT("Jet_RollRight_KBM")), LeftStick },
			{ EFlightText::YawLeft, Rebindable(TEXT("Jet_YawLeft_KBM")), Rebindable(TEXT("Jet_YawLeft_Pad")) },
			{ EFlightText::YawRight, Rebindable(TEXT("Jet_YawRight_KBM")), Rebindable(TEXT("Jet_YawRight_Pad")) },
			{ EFlightText::ThrottleUp, Rebindable(TEXT("Jet_ThrottleUp_KBM")), Rebindable(TEXT("Jet_ThrottleUp_Pad")) },
			{ EFlightText::ThrottleDown, Rebindable(TEXT("Jet_ThrottleDown_KBM")), Rebindable(TEXT("Jet_ThrottleDown_Pad")) },
			{ EFlightText::Afterburner, Rebindable(TEXT("Jet_Afterburner_KBM")), Rebindable(TEXT("Jet_Afterburner_Pad")) },
			{ EFlightText::AutoLevel, Rebindable(TEXT("Jet_AutoLevel_KBM")), Rebindable(TEXT("Jet_AutoLevel_Pad")) },
			{ EFlightText::FreeLook, Rebindable(TEXT("Jet_FreeLook_KBM")), RightStick },
			{ EFlightText::Look, Mouse, FBindingCell() },
			{ EFlightText::Gravity, Rebindable(TEXT("Jet_Gravity_KBM")), Rebindable(TEXT("Jet_Gravity_Pad")) },
			{ EFlightText::RespawnHold, Rebindable(TEXT("Jet_Respawn_KBM")), Rebindable(TEXT("Jet_Respawn_Pad")) },
		};
	}
	if (Mode == EShipControlMode::Drive)
	{
		return {
			{ EFlightText::Forward, Rebindable(TEXT("Drive_Forward_KBM")), LeftStick },
			{ EFlightText::Back, Rebindable(TEXT("Drive_Back_KBM")), LeftStick },
			{ EFlightText::TurnLeft, Rebindable(TEXT("Drive_TurnLeft_KBM")), LeftStick },
			{ EFlightText::TurnRight, Rebindable(TEXT("Drive_TurnRight_KBM")), LeftStick },
			{ EFlightText::ThrottleUp, Rebindable(TEXT("Drive_ThrottleUp_KBM")), Rebindable(TEXT("Drive_ThrottleUp_Pad")) },
			{ EFlightText::ThrottleDown, Rebindable(TEXT("Drive_ThrottleDown_KBM")), Rebindable(TEXT("Drive_ThrottleDown_Pad")) },
			{ EFlightText::Afterburner, Rebindable(TEXT("Drive_Afterburner_KBM")), Rebindable(TEXT("Drive_Afterburner_Pad")) },
			{ EFlightText::Aim, Mouse, RightStick },
			{ EFlightText::Gravity, Rebindable(TEXT("Drive_Gravity_KBM")), Rebindable(TEXT("Drive_Gravity_Pad")) },
			{ EFlightText::RespawnHold, Rebindable(TEXT("Drive_Respawn_KBM")), Rebindable(TEXT("Drive_Respawn_Pad")) },
		};
	}
	return {
		{ EFlightText::Forward, Rebindable(TEXT("OW_Forward_KBM")), LeftStick },
		{ EFlightText::Back, Rebindable(TEXT("OW_Back_KBM")), LeftStick },
		{ EFlightText::Left, Rebindable(TEXT("OW_Left_KBM")), LeftStick },
		{ EFlightText::Right, Rebindable(TEXT("OW_Right_KBM")), LeftStick },
		{ EFlightText::Up, Rebindable(TEXT("OW_Up_KBM")), Rebindable(TEXT("OW_Up_Pad")) },
		{ EFlightText::Down, Rebindable(TEXT("OW_Down_KBM")), Rebindable(TEXT("OW_Down_Pad")) },
		{ EFlightText::Look, Mouse, RightStick },
		{ EFlightText::AutoLevel, Rebindable(TEXT("OW_AutoLevel_KBM")), Rebindable(TEXT("OW_AutoLevel_Pad")) },
		{ EFlightText::BrakeHold, Rebindable(TEXT("OW_Brake_KBM")), Rebindable(TEXT("OW_Brake_Pad")) },
		{ EFlightText::Gravity, Rebindable(TEXT("OW_Gravity_KBM")), Rebindable(TEXT("OW_Gravity_Pad")) },
		{ EFlightText::RespawnHold, Rebindable(TEXT("OW_Respawn_KBM")), Rebindable(TEXT("OW_Respawn_Pad")) },
	};
}

TArray<FBindingOverlayLine> BindingCatalog::OverlayLines(EShipControlMode Mode, EBindingDevice Device)
{
	const bool bPad = Device == EBindingDevice::Gamepad;
	TArray<FBindingOverlayLine> Lines;
	if (Mode == EShipControlMode::Jet && bPad)
	{
		Lines = {
			{ EFlightText::PitchRoll, { Fixed(EKeys::Gamepad_Left2D) } },
			{ EFlightText::YawLeftRight, { Rebindable(TEXT("Jet_YawLeft_Pad")), Rebindable(TEXT("Jet_YawRight_Pad")) } },
			{ EFlightText::ThrottleUpDown, { Rebindable(TEXT("Jet_ThrottleUp_Pad")), Rebindable(TEXT("Jet_ThrottleDown_Pad")) } },
			{ EFlightText::Afterburner, { Rebindable(TEXT("Jet_Afterburner_Pad")) } },
			{ EFlightText::AutoLevel, { Rebindable(TEXT("Jet_AutoLevel_Pad")) } },
			{ EFlightText::FreeLook, { Fixed(EKeys::Gamepad_Right2D) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("Jet_Gravity_Pad")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("Jet_Respawn_Pad")) } },
		};
	}
	else if (Mode == EShipControlMode::Jet)
	{
		Lines = {
			{ EFlightText::NoseDownUp, { Rebindable(TEXT("Jet_PitchDown_KBM")), Rebindable(TEXT("Jet_PitchUp_KBM")) } },
			{ EFlightText::RollLeftRight, { Rebindable(TEXT("Jet_RollLeft_KBM")), Rebindable(TEXT("Jet_RollRight_KBM")) } },
			{ EFlightText::YawLeftRight, { Rebindable(TEXT("Jet_YawLeft_KBM")), Rebindable(TEXT("Jet_YawRight_KBM")) } },
			{ EFlightText::ThrottleUpDown, { Rebindable(TEXT("Jet_ThrottleUp_KBM")), Rebindable(TEXT("Jet_ThrottleDown_KBM")) } },
			{ EFlightText::Afterburner, { Rebindable(TEXT("Jet_Afterburner_KBM")) } },
			{ EFlightText::AutoLevel, { Rebindable(TEXT("Jet_AutoLevel_KBM")) } },
			{ EFlightText::FreeLookHold, { Rebindable(TEXT("Jet_FreeLook_KBM")) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("Jet_Gravity_KBM")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("Jet_Respawn_KBM")) } },
		};
	}
	else if (Mode == EShipControlMode::Drive && bPad)
	{
		Lines = {
			{ EFlightText::MoveTurn, { Fixed(EKeys::Gamepad_Left2D) } },
			{ EFlightText::Aim, { Fixed(EKeys::Gamepad_Right2D) } },
			{ EFlightText::ThrottleUpDown, { Rebindable(TEXT("Drive_ThrottleUp_Pad")), Rebindable(TEXT("Drive_ThrottleDown_Pad")) } },
			{ EFlightText::Afterburner, { Rebindable(TEXT("Drive_Afterburner_Pad")) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("Drive_Gravity_Pad")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("Drive_Respawn_Pad")) } },
		};
	}
	else if (Mode == EShipControlMode::Drive)
	{
		Lines = {
			{ EFlightText::ForwardBack, { Rebindable(TEXT("Drive_Forward_KBM")), Rebindable(TEXT("Drive_Back_KBM")) } },
			{ EFlightText::TurnLeftRight, { Rebindable(TEXT("Drive_TurnLeft_KBM")), Rebindable(TEXT("Drive_TurnRight_KBM")) } },
			{ EFlightText::ThrottleUpDown, { Rebindable(TEXT("Drive_ThrottleUp_KBM")), Rebindable(TEXT("Drive_ThrottleDown_KBM")) } },
			{ EFlightText::Afterburner, { Rebindable(TEXT("Drive_Afterburner_KBM")) } },
			{ EFlightText::Aim, { Fixed(EKeys::Mouse2D) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("Drive_Gravity_KBM")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("Drive_Respawn_KBM")) } },
		};
	}
	else if (bPad)
	{
		Lines = {
			{ EFlightText::Move, { Fixed(EKeys::Gamepad_Left2D) } },
			{ EFlightText::UpDown, { Rebindable(TEXT("OW_Up_Pad")), Rebindable(TEXT("OW_Down_Pad")) } },
			{ EFlightText::Look, { Fixed(EKeys::Gamepad_Right2D) } },
			{ EFlightText::AutoLevel, { Rebindable(TEXT("OW_AutoLevel_Pad")) } },
			{ EFlightText::BrakeHold, { Rebindable(TEXT("OW_Brake_Pad")) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("OW_Gravity_Pad")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("OW_Respawn_Pad")) } },
		};
	}
	else
	{
		Lines = {
			{ EFlightText::Move, { Rebindable(TEXT("OW_Forward_KBM")), Rebindable(TEXT("OW_Back_KBM")), Rebindable(TEXT("OW_Left_KBM")), Rebindable(TEXT("OW_Right_KBM")) } },
			{ EFlightText::UpDown, { Rebindable(TEXT("OW_Up_KBM")), Rebindable(TEXT("OW_Down_KBM")) } },
			{ EFlightText::Look, { Fixed(EKeys::Mouse2D) } },
			{ EFlightText::AutoLevel, { Rebindable(TEXT("OW_AutoLevel_KBM")) } },
			{ EFlightText::BrakeHold, { Rebindable(TEXT("OW_Brake_KBM")) } },
			{ EFlightText::Gravity, { Rebindable(TEXT("OW_Gravity_KBM")) } },
			{ EFlightText::RespawnHold, { Rebindable(TEXT("OW_Respawn_KBM")) } },
		};
	}
	if (bPad)
	{
		Lines.Add({ EFlightText::Pause, { Fixed(EKeys::Gamepad_Special_Right) } });
	}
	else
	{
		Lines.Add({ EFlightText::Pause, { Fixed(EKeys::Escape), Fixed(EKeys::P) } });
	}
	return Lines;
}
