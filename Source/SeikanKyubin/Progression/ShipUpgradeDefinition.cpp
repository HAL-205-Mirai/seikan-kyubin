#include "Progression/ShipUpgradeDefinition.h"

static_assert(UE_ARRAY_COUNT(UShipUpgradeDefinition::PickupRadiusCm) == ShipUpgrade::MaxLevel);

float UShipUpgradeDefinition::GetValue(const EShipUpgrade Upgrade, const int32 Level, const float Level0Value) const
{
	if (Level <= 0)
	{
		return Level0Value;
	}
	const int32 Index = FMath::Min(Level, ShipUpgrade::MaxLevel) - 1;
	switch (Upgrade)
	{
	case EShipUpgrade::PickupRange:
		return PickupRadiusCm[Index];
	case EShipUpgrade::MaxSpeed:
		return TopSpeedScale[Index];
	case EShipUpgrade::Afterburner:
		return AfterburnerScale[Index];
	case EShipUpgrade::Turning:
		return TurnRateScale[Index];
	default:
		return Level0Value;
	}
}

int32 UShipUpgradeDefinition::GetCargoCapacity(const int32 PickupLevel, const int32 Level0Capacity) const
{
	return PickupLevel <= 0 ? Level0Capacity : CargoCapacity[FMath::Min(PickupLevel, ShipUpgrade::MaxLevel) - 1];
}
