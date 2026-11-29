#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "UObject/Object.h"
#include "OrderStrategy.generated.h"

class UCargoTypeDefinition;

/** What the board needs to add one order. */
struct FOrderDraft
{
	const UCargoTypeDefinition* CargoType = nullptr;
	FDeliveryPlaceRef PickupPlace;
	FDeliveryDestination Destination;
};

/** The places a strategy can choose from for one system's next order, and what the world offers besides. */
struct FOrderCandidates
{
	/** The system of every pickup: the system definition asset's name. */
	FName PickupSystemId;
	/** The capturable planets of PickupSystemId where no other offered order is picked up. */
	TArray<FDeliveryPlaceRef> Pickups;
	/** Every capturable planet in the world. */
	TArray<FDeliveryPlaceRef> All;
	bool bHasShootingGate = false;
};

/** Turns the candidate places into the next order. Never touches the world. */
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced)
class SEIKANKYUBIN_API UOrderStrategy : public UObject
{
	GENERATED_BODY()

public:
	/** Unset when the candidates cannot make an order. */
	virtual TOptional<FOrderDraft> MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const
		PURE_VIRTUAL(UOrderStrategy::MakeOrder, return {};);

	/** The cargo every order of this strategy carries. */
	UPROPERTY(EditAnywhere, Category="Order")
	TObjectPtr<UCargoTypeDefinition> CargoType;
};

UENUM()
enum class EPlanetPairScope : uint8
{
	/** The destination is another planet of the pickup's system. */
	SameSystem,
	/** The destination is a planet of any other system. */
	OtherSystem
};

/** One order of CargoType from a random pickup candidate to a random planet of Scope, delivered on the ship's arrival. */
UCLASS(meta=(DisplayName="Random Planet Pair"))
class SEIKANKYUBIN_API URandomPlanetPairStrategy : public UOrderStrategy
{
	GENERATED_BODY()

public:
	virtual TOptional<FOrderDraft> MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const override;

	UPROPERTY(EditAnywhere, Category="Order")
	EPlanetPairScope Scope = EPlanetPairScope::SameSystem;
};

/**
 * One order of CargoType from a random pickup candidate to a planet of another system. The cargo can arrive on the
 * ship or via a shooting gate. Makes no order while the world has no shooting gate.
 */
UCLASS(meta=(DisplayName="Gate Shot"))
class SEIKANKYUBIN_API UGateShotStrategy : public UOrderStrategy
{
	GENERATED_BODY()

public:
	virtual TOptional<FOrderDraft> MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const override;
};
