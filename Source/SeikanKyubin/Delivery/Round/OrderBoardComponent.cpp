#include "Delivery/Round/OrderBoardComponent.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "GameRound/GameRoundClockComponent.h"

FOrderId UOrderBoardComponent::Add(const UCargoTypeDefinition* CargoType, const FDeliveryPlaceRef& PickupPlace,
	const FDeliveryDestination& Destination, EOrderObjective Objective, float TargetSpeedMs, bool bInitialRoundOffer)
{
	const FOrderId Id{ NextOrderValue++ };
	UDeliveryOrder* Order = NewObject<UDeliveryOrder>(this);
	Order->Initialize(Id, CargoType, PickupPlace, Destination, Objective, TargetSpeedMs);
	Orders.Add(Order);
	Publish(DeliveryTags::OrderOffered, nullptr, *Order, PickupPlace, bInitialRoundOffer);
	return Id;
}

bool UOrderBoardComponent::TryPickup(FOrderId OrderId, APawn* Ship)
{
	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	const bool bAnyOrderCarried = Orders.ContainsByPredicate([](const UDeliveryOrder* Carried)
	{
		return Carried->GetState() == EOrderState::Carrying;
	});
	UDeliveryOrder* Order = FindOrder(OrderId);
	if (bAnyOrderCarried || !Order || !Order->TryPickUp())
	{
		return false;
	}
	Publish(DeliveryTags::CargoPickedUp, Ship, *Order, Order->GetPickupPlace());
	return true;
}

bool UOrderBoardComponent::ReturnToOffered(FOrderId OrderId, APawn* Ship)
{
	UDeliveryOrder* Order = FindOrder(OrderId);
	if (!Order || !Order->TryReturnToOffered())
	{
		return false;
	}
	Publish(DeliveryTags::CargoDropped, Ship, *Order, Order->GetPickupPlace());
	return true;
}

bool UOrderBoardComponent::Complete(FOrderId OrderId)
{
	UDeliveryOrder* Order = FindOrder(OrderId);
	if (!Order || !Order->TryComplete())
	{
		return false;
	}
	Orders.Remove(Order);
	LastDeliveryPlace = Order->GetDestinations().Last().Place;
	Publish(DeliveryTags::OrderCompleted, nullptr, *Order, *LastDeliveryPlace);
	return true;
}

bool UOrderBoardComponent::Withdraw(FOrderId OrderId)
{
	UDeliveryOrder* Order = FindOrder(OrderId);
	if (!Order)
	{
		return false;
	}
	Publish(DeliveryTags::OrderWithdrawn, nullptr, *Order, Order->GetPickupPlace());
	Orders.Remove(Order);
	return true;
}

void UOrderBoardComponent::WithdrawAll()
{
	const TArray<TObjectPtr<UDeliveryOrder>> Withdrawn = Orders;
	for (const UDeliveryOrder* Order : Withdrawn)
	{
		Withdraw(Order->GetId());
	}
	LastDeliveryPlace.Reset();
}

UDeliveryOrder* UOrderBoardComponent::FindOrder(FOrderId OrderId) const
{
	const TObjectPtr<UDeliveryOrder>* Found = Orders.FindByPredicate([OrderId](const UDeliveryOrder* Order)
	{
		return Order->GetId() == OrderId;
	});
	return Found ? Found->Get() : nullptr;
}

void UOrderBoardComponent::Publish(const FGameplayTag& Type, APawn* Ship, const UDeliveryOrder& Order,
	const FDeliveryPlaceRef& Place, bool bInitialRoundOffer) const
{
	if (UDeliveryEventsComponent* Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>())
	{
		FDeliveryFact Fact = MakeDeliveryFact(GetWorld(), Type, Ship, Order.GetId(), Order.GetCargoType(), Place);
		Fact.bInitialRoundOffer = bInitialRoundOffer;
		Events->Publish(Fact);
	}
}
