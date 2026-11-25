#include "Delivery/Orders/DeliveryOrder.h"

#include "Delivery/Orders/CargoTypeDefinition.h"

void UDeliveryOrder::Initialize(FOrderId InId, const UCargoTypeDefinition* InCargoType, const FDeliveryPlaceRef& InPickupPlace,
	const FDeliveryDestination& InDestination)
{
	Id = InId;
	State = EOrderState::Offered;
	CargoType = InCargoType;
	PickupPlace = InPickupPlace;
	Destinations = { InDestination };
	Rule = InCargoType && InCargoType->RuleTemplate ? DuplicateObject(InCargoType->RuleTemplate.Get(), this) : nullptr;
}

ECargoRuleResult UDeliveryOrder::GetRuleResult() const
{
	if (!Rule)
	{
		return ECargoRuleResult::NoRule;
	}
	return Rule->HasFailed() ? ECargoRuleResult::Failed : ECargoRuleResult::Achieved;
}

bool UDeliveryOrder::TryPickUp()
{
	if (State != EOrderState::Offered)
	{
		return false;
	}
	State = EOrderState::Carrying;
	return true;
}

bool UDeliveryOrder::TryReturnToOffered()
{
	if (State != EOrderState::Carrying)
	{
		return false;
	}
	State = EOrderState::Offered;
	return true;
}

bool UDeliveryOrder::TryMarkDestinationServed(EDestinationKind Kind, const FDeliveryPlaceRef& Place)
{
	const int32 Index = FindUnservedDestinationIndex(Kind, Place);
	if (State != EOrderState::Carrying || Index == INDEX_NONE)
	{
		return false;
	}
	Destinations[Index].bServed = true;
	return true;
}

bool UDeliveryOrder::TryComplete()
{
	if (State != EOrderState::Carrying || !AreAllDestinationsServed())
	{
		return false;
	}
	State = EOrderState::Completed;
	return true;
}

bool UDeliveryOrder::HasUnservedDestination(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const
{
	return FindUnservedDestinationIndex(Kind, Place) != INDEX_NONE;
}

bool UDeliveryOrder::AreAllDestinationsServed() const
{
	return !Destinations.ContainsByPredicate([](const FDeliveryDestination& Destination) { return !Destination.bServed; });
}

const FDeliveryDestination* UDeliveryOrder::FindUnservedDestination(EDestinationKind Kind) const
{
	return Destinations.FindByPredicate([Kind](const FDeliveryDestination& Destination)
	{
		return !Destination.bServed && Destination.Kind == Kind;
	});
}

int32 UDeliveryOrder::FindUnservedDestinationIndex(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const
{
	return Destinations.IndexOfByPredicate([Kind, &Place](const FDeliveryDestination& Destination)
	{
		return !Destination.bServed && Destination.Kind == Kind && Destination.Place == Place;
	});
}
