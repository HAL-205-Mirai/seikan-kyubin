#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShipUpgradeDefinition.generated.h"

UENUM(BlueprintType)
enum class EShipUpgrade : uint8
{
	PickupRange,
	MaxSpeed,
	Afterburner,
	Turning,
	Count UMETA(Hidden)
};

namespace ShipUpgrade
{
	inline constexpr int32 MaxLevel = 3;
	inline constexpr int32 Count = static_cast<int32>(EShipUpgrade::Count);
}

class UTexture2D;

/** How one upgrade shows on the HUD: the UPGRADE row's slot and a planet tag's reward. */
USTRUCT(BlueprintType)
struct FShipUpgradeHudLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hud")
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hud")
	FText DisplayName;
};

/** What each level of each ship upgrade is worth. Entry 0 is level 1; level 0 is the ship's own tuning. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UShipUpgradeDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The pickup sphere's radius at this level; it replaces the cargo tuning's PickupRadiusCm. */
	UPROPERTY(EditAnywhere, Category = "Upgrades", meta = (ClampMin = "0", Units = "cm"))
	float PickupRadiusCm[3] = { 2000.f, 4000.f, 8000.f };

	/** The cargo ring's capacity at this PickupRange level; it replaces the cargo tuning's Capacity. */
	UPROPERTY(EditAnywhere, Category = "Upgrades", meta = (ClampMin = "1"))
	int32 CargoCapacity[3] = { 90, 120, 180 };

	/** Multiplies the ship tuning's TopSpeed at this level. */
	UPROPERTY(EditAnywhere, Category = "Upgrades", meta = (ClampMin = "0"))
	float TopSpeedScale[3] = { 1.15f, 1.3f, 1.5f };

	/** Multiplies the ship tuning's AfterburnerMultiplier at this level. */
	UPROPERTY(EditAnywhere, Category = "Upgrades", meta = (ClampMin = "0"))
	float AfterburnerScale[3] = { 1.1f, 1.2f, 1.3f };

	/** Multiplies the ship tuning's TurnRate and PitchRate at this level. */
	UPROPERTY(EditAnywhere, Category = "Upgrades", meta = (ClampMin = "0"))
	float TurnRateScale[3] = { 1.15f, 1.3f, 1.5f };

	/** One entry per upgrade, in EShipUpgrade order. */
	UPROPERTY(EditAnywhere, Category = "Hud", meta = (ArraySizeEnum = "EShipUpgrade"))
	FShipUpgradeHudLook Looks[4];

	const FShipUpgradeHudLook& GetHudLook(EShipUpgrade Upgrade) const { return Looks[static_cast<int32>(Upgrade)]; }

	/** Upgrade's value at Level (clamped to MaxLevel); Level0Value at level 0 or below. */
	float GetValue(EShipUpgrade Upgrade, int32 Level, float Level0Value) const;

	/** The cargo capacity at this PickupRange level (clamped to MaxLevel); Level0Capacity at level 0 or below. */
	int32 GetCargoCapacity(int32 PickupLevel, int32 Level0Capacity) const;
};

static_assert(sizeof(UShipUpgradeDefinition::Looks) / sizeof(FShipUpgradeHudLook) == ShipUpgrade::Count);
