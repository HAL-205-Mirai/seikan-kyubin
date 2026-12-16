#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Progression/ShipUpgradeDefinition.h"
#include "SKKBProgressionComponent.generated.h"

class APlanet;
class UCargoReceiverComponent;
class UCargoTypeDefinition;
enum class EPlanetRewardType : uint8;

enum class EPlanetRewardContent : uint8
{
	None,
	Upgrade,
	Unlock
};

/** What one planet gives when it is satisfied. */
struct FPlanetReward
{
	EPlanetRewardContent Content = EPlanetRewardContent::None;
	/** Read with Content == Upgrade: this upgrade goes up one level. */
	EShipUpgrade Upgrade = EShipUpgrade::PickupRange;
	/** Read with Content == Unlock: this cargo is unlocked. */
	const UCargoTypeDefinition* Cargo = nullptr;

	bool operator==(const FPlanetReward& Other) const = default;
};

class USKKBProgressionComponent;

namespace ProgressionDebug
{
	/** The upgrade's name, the cargo asset's name without its DA_CargoType_ prefix, or "-" for no reward. */
	SEIKANKYUBIN_API FString RewardLabel(const FPlanetReward& Reward);

	/** The cargo asset's name without its DA_CargoType_ prefix. */
	SEIKANKYUBIN_API FString CargoName(const UCargoTypeDefinition& Cargo);

	/** Every upgrade's level, then the cargos unlocked this round. */
	SEIKANKYUBIN_API FString StatusLine(const USKKBProgressionComponent& Progression);
}

DECLARE_MULTICAST_DELEGATE(FOnProgressionChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCargoUnlocked, const UCargoTypeDefinition& /*Cargo*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnUpgradeRaised, EShipUpgrade /*Upgrade*/, int32 /*NewLevel*/);

/**
 * The round's ship upgrades and cargo unlocks. Before the round it deals one expected reward to every planet with an
 * attributes row; a planet whose satisfaction reaches its target gives that reward. When a reward is used up, the
 * unsatisfied planets that show it get another one. Lives on the game state.
 */
UCLASS(ClassGroup = (Progression))
class SEIKANKYUBIN_API USKKBProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The game state's component; null in a world without one. */
	static USKKBProgressionComponent* Get(const UObject* WorldContextObject);

	void SetUpgrades(UShipUpgradeDefinition* InUpgrades) { Upgrades = InUpgrades; }
	const UShipUpgradeDefinition* GetUpgrades() const { return Upgrades; }

	/** Clears every level and unlock and deals the planets' rewards again. */
	void Reset();

	/** One level up, to MaxLevel at most; false at MaxLevel. A satisfied planet's reward, and the debug command. */
	bool RaiseLevel(EShipUpgrade Upgrade);

	/** False when Cargo is already unlocked. A satisfied planet's reward, and the debug command. */
	bool Unlock(const UCargoTypeDefinition& Cargo);

	/** Unlocks every cargo of the owner's director config that is not unlocked at start; the number newly unlocked. */
	int32 UnlockAllCargos();

	/** Raises every ship upgrade to MaxLevel. */
	void RaiseAllUpgrades();

	/** The reward Planet shows now; Content None once nothing is left to claim. */
	FPlanetReward GetPlanetReward(const APlanet* Planet) const;

	int32 GetLevel(EShipUpgrade Upgrade) const { return Levels[static_cast<int32>(Upgrade)]; }

	/** Upgrade's value at its current level; Level0Value at level 0 or without an upgrade definition. */
	float GetUpgradeValue(EShipUpgrade Upgrade, float Level0Value) const;

	/** The cargo ring's capacity at the PickupRange level; Level0Capacity at level 0 or without an upgrade definition. */
	int32 GetCargoCapacity(int32 Level0Capacity) const;

	/** True for a cargo that is unlocked at start or was unlocked this round. */
	bool IsUnlocked(const UCargoTypeDefinition* Cargo) const;

	/** The cargos unlocked this round, in unlock order. */
	const TArray<TObjectPtr<const UCargoTypeDefinition>>& GetUnlockedCargos() const { return UnlockedCargos; }

	/** After a level or an unlock changed, and after Reset. */
	FOnProgressionChanged OnProgressionChanged;
	FOnCargoUnlocked OnCargoUnlocked;
	/** After RaiseLevel raised a level; not at MaxLevel and not on Reset. */
	FOnUpgradeRaised OnUpgradeRaised;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPlanetRewardRecord
	{
		FPlanetReward Reward;
		EPlanetRewardType PreferredKind;
		int32 SystemIndex;
	};

	void DealRewards();
	void ReassignUsedUpRewards();
	void AssignReward(FPlanetRewardRecord& Record);
	bool IsUsedUp(const FPlanetReward& Reward) const;
	TArray<FPlanetReward> CollectAvailableRewards(EPlanetRewardType Kind) const;
	/** How many unsatisfied planets show Reward: in the system first, then overall. */
	TPair<int32, int32> CountPlanetsShowing(const FPlanetReward& Reward, int32 SystemIndex) const;
	void HandleReceiverSatisfied(const UCargoReceiverComponent& Receiver);

	/** The cargos of the owner's order director config that are not unlocked at start, in config order. */
	TArray<const UCargoTypeDefinition*> CollectLockableCargos() const;

	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	TObjectPtr<UShipUpgradeDefinition> Upgrades;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UCargoTypeDefinition>> UnlockedCargos;

	int32 Levels[ShipUpgrade::Count] = {};
	TMap<TWeakObjectPtr<const APlanet>, FPlanetRewardRecord> PlanetRewards;
	FRandomStream Stream;
	FDelegateHandle SatisfiedHandle;
};
