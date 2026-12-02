#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "UObject/Object.h"
#include "DeliveryOrder.generated.h"

class UCargoTypeDefinition;

/** One delivery order: Offered -> Carrying -> Completed, and Carrying -> Offered on a drop. Knows no actor. */
UCLASS()
class SEIKANKYUBIN_API UDeliveryOrder : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(FOrderId InId, const UCargoTypeDefinition* InCargoType, const FDeliveryPlaceRef& InPickupPlace,
		const FDeliveryDestination& InDestination);

	bool TryPickUp();
	bool TryReturnToOffered();
	bool TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place);
	bool TryComplete();

	bool HasUnservedDestination(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const;
	bool AreAllDestinationsServed() const;
	/** The first unserved destination that supports Kind, at any place; null when there is none. */
	const FDeliveryDestination* FindUnservedDestination(EDestinationKind Kind) const;
	uint64 GetActiveShotId() const { return ActiveShotId; }

	FOrderId GetId() const { return Id; }
	EOrderState GetState() const { return State; }
	const UCargoTypeDefinition* GetCargoType() const { return CargoType; }
	const FDeliveryPlaceRef& GetPickupPlace() const { return PickupPlace; }
	const TArray<FDeliveryDestination>& GetDestinations() const { return Destinations; }
	/** This order's own copy of its cargo type's rule; null for cargo without one. */
	UCargoRule* GetRule() const { return Rule; }
	ECargoRuleResult GetRuleResult() const;

private:
	friend class UDeliveryRouterComponent;

	bool TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place, uint64 ShotId);
	uint64 ActiveShotId = 0;

	int32 FindUnservedDestinationIndex(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FOrderId Id;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	EOrderState State = EOrderState::Offered;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<const UCargoTypeDefinition> CargoType;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FDeliveryPlaceRef PickupPlace;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TArray<FDeliveryDestination> Destinations;

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Delivery")
	TObjectPtr<UCargoRule> Rule;
};
