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

/** Turns the candidate places into the next order. Never touches the world. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced)
class SEIKANKYUBIN_API UOrderStrategy : public UObject
{
	GENERATED_BODY()

public:
	/** Unset when the candidates cannot make an order. */
	virtual TOptional<FOrderDraft> MakeOrder(TConstArrayView<FDeliveryPlaceRef> Candidates, FRandomStream& Stream) const
		PURE_VIRTUAL(UOrderStrategy::MakeOrder, return {};);
};

/** One order of CargoType from a random candidate to another, delivered on the ship's arrival. */
UCLASS(meta=(DisplayName="Random Planet Pair"))
class SEIKANKYUBIN_API URandomPlanetPairStrategy : public UOrderStrategy
{
	GENERATED_BODY()

public:
	virtual TOptional<FOrderDraft> MakeOrder(TConstArrayView<FDeliveryPlaceRef> Candidates, FRandomStream& Stream) const override;

	/** The cargo every order of this strategy carries. */
	UPROPERTY(EditAnywhere, Category="Order")
	TObjectPtr<UCargoTypeDefinition> CargoType;
};
