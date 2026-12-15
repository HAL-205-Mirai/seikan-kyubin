#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "OrderBoardComponent.generated.h"

class APawn;
class UCargoTypeDefinition;
class UDeliveryEventsComponent;
class UDeliveryOrder;
struct FGameplayTag;

/**
 * Holds the open orders and moves them through their states, publishing each change on the owner's
 * UDeliveryEventsComponent. A completed order leaves the board. Never judges positions.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderBoardComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	FOrderId Add(const UCargoTypeDefinition* CargoType, const FDeliveryPlaceRef& PickupPlace, const FDeliveryDestination& Destination,
		EOrderObjective Objective = EOrderObjective::None, float TargetSpeedMs = 0.f);
	/** Refused while another order is carried: one order at a time. */
	bool TryPickup(FOrderId OrderId, APawn* Ship);
	bool ReturnToOffered(FOrderId OrderId, APawn* Ship);
	bool Complete(FOrderId OrderId);
	/** Takes one order off the board, publishing Order.Withdrawn while it is still on the board; false for an unknown id. */
	bool Withdraw(FOrderId OrderId);
	/** Takes every order off the board, publishing Order.Withdrawn for each while it is still on the board. */
	void WithdrawAll();

	UDeliveryOrder* FindOrder(FOrderId OrderId) const;
	const TArray<TObjectPtr<UDeliveryOrder>>& GetOrders() const { return Orders; }

private:
	void Publish(const FGameplayTag& Type, APawn* Ship, const UDeliveryOrder& Order, const FDeliveryPlaceRef& Place) const;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TArray<TObjectPtr<UDeliveryOrder>> Orders;

	int32 NextOrderValue = 1;
};
