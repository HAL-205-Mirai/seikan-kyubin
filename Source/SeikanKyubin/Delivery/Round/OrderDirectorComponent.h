#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "OrderDirectorComponent.generated.h"

class UOrderBoardComponent;
class UOrderDirectorConfig;
class UStellarSystemDefinition;
struct FSystemOrderSettings;

/** One order the director may make: a cargo, what its delivery asks, and the ship route that serves it. */
struct FOrderChoice
{
	const UCargoTypeDefinition* CargoType = nullptr;
	EOrderObjective Objective = EOrderObjective::None;
	/** INDEX_NONE for a Shooting Gate order, which needs no ship route entry. */
	int32 EntryIndex = INDEX_NONE;
};

/**
 * Keeps the owner's UOrderBoardComponent supplied: while no order is carried, it tops every system of Config up to its
 * MinOfferedOrders with orders that system's strategies make. It offers none while the owner's round opening plays.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOrderDirectorComponent();

	void BeginRound() { bInitialOfferPending = true; }

	void SetConfig(UOrderDirectorConfig* InConfig) { Config = InConfig; }
	const UOrderDirectorConfig* GetConfig() const { return Config; }

	/** Adds the orders every system of Config lacks, when the round is in play and no order is carried; the number added. */
	int32 TryOfferOrders();

	/** The capturable planets of the world, those of PickupSystem without an offered pickup apart, and whether a shooting gate is registered. */
	FOrderCandidates CollectCandidates(const UOrderBoardComponent& Board, const UStellarSystemDefinition& PickupSystem) const;

	/**
	 * A cargo that was just unlocked: among the offered orders picked up in a system with a strategy of Cargo, the one
	 * whose pickup planet is nearest to ShipLocation is withdrawn and that system offers a new order at once, also while
	 * an order is carried. Cargo's entries are drawn first until one order of it is offered. False when no order was
	 * replaced; the next order of a system that has Cargo is then the first of it.
	 */
	bool ReplaceNearestOffer(const UCargoTypeDefinition& Cargo, const FVector& ShipLocation);

	/**
	 * Adds one order of Cargo through its first matching strategy in Config, with no objective and the ship route; false
	 * when the round is not in play or nothing made a draft. The debug command, which ignores the cargo lock.
	 */
	bool AddOrderOfCargo(const UCargoTypeDefinition& Cargo, FOrderId& OutOrderId);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Keeps pickups away from deliveries; a system too small for that uses every free pickup. */
	bool TryOfferOrderIn(UOrderBoardComponent& Board, const FSystemOrderSettings& Settings, bool bInitialRoundOffer);
	bool TryOfferOrderFrom(const FOrderCandidates& Candidates, UOrderBoardComponent& Board,
		const FSystemOrderSettings& Settings, bool bInitialRoundOffer);

	/**
	 * Settings' possible orders in draw order, first choice first: a cargo uniformly among those that can reach a
	 * destination, then one of the objectives it can serve uniformly, then one of its ship routes by weight. The debug
	 * first order comes first. A choice that makes no order is spent for this draw.
	 */
	TArray<FOrderChoice> PickOrderChoices(const FOrderCandidates& Candidates, const FSystemOrderSettings& Settings) const;

	/** False for a cargo the owner's progression component keeps locked; true without that component. */
	bool IsCargoOffered(const UCargoTypeDefinition* Cargo) const;
	void HandleCargoUnlocked(const UCargoTypeDefinition& Cargo);
	void HandleProgressionChanged();

	void WarnNoSystemsOnce();
	void WarnNoDraftOnce(const UStellarSystemDefinition& System, int32 PickupCount);

	/** The systems and their strategies; without it no order is offered. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery")
	TObjectPtr<UOrderDirectorConfig> Config;

	/** The unlocked cargo whose first order is still to be offered. */
	UPROPERTY(Transient)
	TObjectPtr<const UCargoTypeDefinition> ForcedCargo;

	FRandomStream Stream;
	bool bInitialOfferPending = false;
	bool bOfferedFirstOrder = false;
	bool bWarnedNoSystems = false;
	TSet<FName> SystemsWarnedNoDraft;
};
