#include "Flight/Input/FlightSettingsSave.h"

bool UFlightSettingsSave::IsPitchInverted(EShipControlMode Mode) const
{
	switch (Mode)
	{
	case EShipControlMode::Jet:
		return bInvertJetPitch || bInvertFlightPitch;
	case EShipControlMode::Drive:
		return bInvertDrivePitch;
	default:
		return bInvertOuterWildsPitch || bInvertFlightPitch;
	}
}

float UFlightSettingsSave::GetMouseSensitivityScale() const
{
	if (SaveVersion >= 1 || MouseSensitivityScale == 1.f)
	{
		return MouseSensitivityScale;
	}
	return MouseSensitivityScale / OldMouseSensitivityRatio;
}

void UFlightSettingsSave::SetPitchInverted(EShipControlMode Mode, bool bInverted)
{
	switch (Mode)
	{
	case EShipControlMode::Jet:
		bInvertJetPitch = bInverted;
		break;
	case EShipControlMode::Drive:
		bInvertDrivePitch = bInverted;
		break;
	default:
		bInvertOuterWildsPitch = bInverted;
		break;
	}
}
