#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Progression/ShipUpgradeDefinition.h"
#include "SKKBProgressionComponent.generated.h"

class APlanet;
class UCargoReceiverComponent;
class UCargoTypeDefinition;

enum class EPlanetRewardContent : uint8
{
	None,
	Upgrade,
	Unlock
};

/** What one planet gives when it is satisfied, fixed before the round starts. */
struct FPlanetReward
{
	EPlanetRewardContent Content = EPlanetRewardContent::None;
	/** Read with Content == Upgrade: this upgrade goes up one level. */
	EShipUpgrade Upgrade = EShipUpgrade::PickupRange;
	/** Read with Content == Unlock: this cargo is unlocked. */
	const UCargoTypeDefinition* Cargo = nullptr;
};

namespace ProgressionDeal
{
	/**
	 * One entry per Upgrade planet, from a shuffled deck that holds every upgrade MaxLevel times: with more planets than
	 * cards the rest are unset, with fewer some cards stay in the deck.
	 */
	SEIKANKYUBIN_API TArray<TOptional<EShipUpgrade>> DealUpgrades(int32 PlanetCount, FRandomStream& Stream);

	/**
	 * Per system, the cargo index of each of its Unlock planets. The cargos are shuffled once into a ring and each
	 * system takes the next ones, so one system never holds a cargo twice; a planet beyond CargoCount gets INDEX_NONE.
	 */
	SEIKANKYUBIN_API TArray<TArray<int32>> DealUnlocks(TConstArrayView<int32> UnlockPlanetCounts, int32 CargoCount, FRandomStream& Stream);
}

class USKKBProgressionComponent;

namespace ProgressionDebug
{
	/** The upgrade's name, the cargo asset's name without its DA_CargoType_ prefix, or "-" for no reward. */
	SEIKANKYUBIN_API FString RewardLabel(const FPlanetReward& Reward);

	/** Every upgrade's level, then the cargos unlocked this round. */
	SEIKANKYUBIN_API FString StatusLine(const USKKBProgressionComponent& Progression);
}

DECLARE_MULTICAST_DELEGATE(FOnProgressionChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCargoUnlocked, const UCargoTypeDefinition& /*Cargo*/);

/**
 * The round's ship upgrades and cargo unlocks. Before the round it deals one reward to every planet with an attributes
 * row; a planet whose satisfaction reaches its target gives that reward. Lives on the game state.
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

	/** The reward dealt to Planet; Content None for a planet without one. */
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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	void DealRewards();
	void HandleReceiverSatisfied(const UCargoReceiverComponent& Receiver);

	/** The cargos of the owner's order director config that are not unlocked at start, in config order. */
	TArray<const UCargoTypeDefinition*> CollectLockableCargos() const;

	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	TObjectPtr<UShipUpgradeDefinition> Upgrades;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UCargoTypeDefinition>> UnlockedCargos;

	int32 Levels[ShipUpgrade::Count] = {};
	TMap<TWeakObjectPtr<const APlanet>, FPlanetReward> PlanetRewards;
	FRandomStream Stream;
	FDelegateHandle SatisfiedHandle;
};
