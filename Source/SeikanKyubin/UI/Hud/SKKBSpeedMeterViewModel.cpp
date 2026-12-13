#include "UI/Hud/SKKBSpeedMeterViewModel.h"

namespace
{
	constexpr int32 MaxShownSpeed = 999;
}

void USKKBSpeedMeterViewModel::SetSpeedMs(float InSpeedMs)
{
	UE_MVVM_SET_PROPERTY_VALUE(SpeedMs, InSpeedMs);
	const int32 ShownSpeed = FMath::Clamp(FMath::RoundToInt(InSpeedMs), 0, MaxShownSpeed);
	if (ShownSpeed == LastShownSpeed)
	{
		return;
	}
	LastShownSpeed = ShownSpeed;
	UE_MVVM_SET_PROPERTY_VALUE(SpeedText, FText::AsNumber(ShownSpeed, &FNumberFormattingOptions::DefaultNoGrouping()));
}

void USKKBSpeedMeterViewModel::SetBoostEnergy01(float Energy01)
{
	UE_MVVM_SET_PROPERTY_VALUE(BoostEnergy01, FMath::Clamp(Energy01, 0.f, 1.f));
}

void USKKBSpeedMeterViewModel::SetDrift01(float InDrift01)
{
	UE_MVVM_SET_PROPERTY_VALUE(Drift01, FMath::Clamp(InDrift01, 0.f, 1.f));
}

void USKKBSpeedMeterViewModel::SetSpeedCaps(float InCruiseCapMs, float InBoostCapMs)
{
	UE_MVVM_SET_PROPERTY_VALUE(CruiseCapMs, InCruiseCapMs);
	UE_MVVM_SET_PROPERTY_VALUE(BoostCapMs, InBoostCapMs);
}

void USKKBSpeedMeterViewModel::SetBurning(bool bInBurning)
{
	UE_MVVM_SET_PROPERTY_VALUE(bBurning, bInBurning);
}
