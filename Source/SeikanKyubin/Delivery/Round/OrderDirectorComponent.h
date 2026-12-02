#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "OrderDirectorComponent.generated.h"

class UOrderBoardComponent;
class UOrderDirectorConfig;
class UStellarSystemDefinition;
struct FSystemOrderSettings;

/** One route entry the director may draw, with the objective its mode gives. */
struct FOrderChoice
{
	int32 EntryIndex = INDEX_NONE;
	EOrderObjective Objective = EOrderObjective::None;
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

	void SetConfig(UOrderDirectorConfig* InConfig) { Config = InConfig; }

	/** Adds the orders every system of Config lacks, when the round is in play and no order is carried; the number added. */
	int32 TryOfferOrders();

	/** The capturable planets of the world, those of PickupSystem without an offered pickup apart, and whether a shooting gate is registered. */
	FOrderCandidates CollectCandidates(const UOrderBoardComponent& Board, const UStellarSystemDefinition& PickupSystem) const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool TryOfferOrderIn(UOrderBoardComponent& Board, const FSystemOrderSettings& Settings);

	/**
	 * Settings' route entries and objectives in draw order, first choice first: a cargo uniformly among those that can
	 * reach a destination, then one of its objectives uniformly, then one of that objective's entries by weight. The
	 * debug first order comes first. A drawn entry that makes no order is spent for this draw.
	 */
	TArray<FOrderChoice> PickOrderChoices(const FOrderCandidates& Candidates, const FSystemOrderSettings& Settings) const;

	void WarnNoSystemsOnce();
	void WarnNoDraftOnce(const UStellarSystemDefinition& System, int32 PickupCount);

	/** The systems and their strategies; without it no order is offered. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery")
	TObjectPtr<UOrderDirectorConfig> Config;

	FRandomStream Stream;
	bool bOfferedFirstOrder = false;
	bool bWarnedNoSystems = false;
	TSet<FName> SystemsWarnedNoDraft;
};
