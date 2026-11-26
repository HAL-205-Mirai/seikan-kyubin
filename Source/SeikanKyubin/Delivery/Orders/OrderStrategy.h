#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "UObject/Object.h"
#include "OrderStrategy.generated.h"

class UCargoTypeDefinition;
class UStellarSystemDefinition;

/** What the board needs to add one order. */
struct FOrderDraft
{
	const UCargoTypeDefinition* CargoType = nullptr;
	FDeliveryPlaceRef PickupPlace;
	FDeliveryDestination Destination;
};

/** The places a strategy can choose from, and what the world offers besides. */
struct FOrderCandidates
{
	/** The capturable planets of the allowed systems. */
	TArray<FDeliveryPlaceRef> Allowed;
	/** Every capturable planet in the world, allowed or not. */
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
};

/** One order of CargoType from a random allowed candidate to another, delivered on the ship's arrival. */
UCLASS(meta=(DisplayName="Random Planet Pair"))
class SEIKANKYUBIN_API URandomPlanetPairStrategy : public UOrderStrategy
{
	GENERATED_BODY()

public:
	virtual TOptional<FOrderDraft> MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const override;

	/** The cargo every order of this strategy carries. */
	UPROPERTY(EditAnywhere, Category="Order")
	TObjectPtr<UCargoTypeDefinition> CargoType;
};

/**
 * One order of CargoType from an allowed planet of PickupSystem to a planet of another system, allowed or not.
 * The cargo can arrive on the ship or via a shooting gate. Makes no order while the world has no shooting gate.
 */
UCLASS(meta=(DisplayName="Gate Shot"))
class SEIKANKYUBIN_API UGateShotStrategy : public UOrderStrategy
{
	GENERATED_BODY()

public:
	virtual TOptional<FOrderDraft> MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const override;

	/** The cargo every order of this strategy carries. */
	UPROPERTY(EditAnywhere, Category="Order")
	TObjectPtr<UCargoTypeDefinition> CargoType;

	/** The system of every pickup; it must also be one of the director's allowed systems. */
	UPROPERTY(EditAnywhere, Category="Order")
	TObjectPtr<UStellarSystemDefinition> PickupSystem;
};
