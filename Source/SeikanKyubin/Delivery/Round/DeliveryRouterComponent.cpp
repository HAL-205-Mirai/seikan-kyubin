#include "Delivery/Round/DeliveryRouterComponent.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "GameRound/GameRoundClockComponent.h"

bool UDeliveryRouterComponent::ReportShipArrival(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place)
{
	return ServeAndComplete(EDestinationKind::ShipArrival, Ship, OrderId, Place, {});
}

bool UDeliveryRouterComponent::ReportGatePass(APawn* Ship, const FVector& GateLocation, const FVector& LaunchDirection)
{
	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	const UCargoHoldComponent* Hold = Ship ? Ship->FindComponentByClass<UCargoHoldComponent>() : nullptr;
	const UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	UCargoShotComponent* CargoShots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	UDeliveryEventsComponent* Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	if (!Hold || !Board || !CargoShots || !Events)
	{
		return false;
	}
	bool bLaunched = false;
	const TArray<FCargoItem> HeldItems = Hold->GetItems();
	for (const FCargoItem& Item : HeldItems)
	{
		const UDeliveryOrder* Order = Board->FindOrder(Item.OrderId);
		const FDeliveryDestination* Target = Order && Order->GetState() == EOrderState::Carrying
			? Order->FindUnservedDestination(EDestinationKind::GateShot)
			: nullptr;
		if (!Target)
		{
			continue;
		}
		// The shot exists before the fact, so a visual that hears Cargo.Launched can already follow it.
		CargoShots->Launch(Item.OrderId, Ship, Order->GetCargoType(), GateLocation, LaunchDirection, Target->Place);
		Events->Publish(MakeDeliveryFact(GetWorld(), DeliveryTags::CargoLaunched, Ship, Item.OrderId, Order->GetCargoType(),
			Target->Place, GateLocation));
		bLaunched = true;
	}
	return bLaunched;
}

bool UDeliveryRouterComponent::ReportCargoImpact(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place,
	const FVector& ImpactLocation)
{
	return ServeAndComplete(EDestinationKind::GateShot, Ship, OrderId, Place, ImpactLocation);
}

void UDeliveryRouterComponent::RegisterShootingGate(const AActor* Gate)
{
	ShootingGates.AddUnique(Gate);
}

void UDeliveryRouterComponent::UnregisterShootingGate(const AActor* Gate)
{
	ShootingGates.Remove(Gate);
}

bool UDeliveryRouterComponent::HasShootingGate() const
{
	return ShootingGates.ContainsByPredicate([](const TWeakObjectPtr<const AActor>& Gate) { return Gate.IsValid(); });
}

TArray<FVector> UDeliveryRouterComponent::GetShootingGateLocations() const
{
	TArray<FVector> Locations;
	for (const TWeakObjectPtr<const AActor>& Gate : ShootingGates)
	{
		if (const AActor* Live = Gate.Get())
		{
			Locations.Add(Live->GetActorLocation());
		}
	}
	return Locations;
}

bool UDeliveryRouterComponent::ServeAndComplete(EDestinationKind Kind, APawn* Ship, FOrderId OrderId,
	const FDeliveryPlaceRef& Place, const TOptional<FVector>& Location)
{
	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	UDeliveryOrder* Order = Board ? Board->FindOrder(OrderId) : nullptr;
	if (!Order || !Order->TryMarkDestinationServed(Kind, Place))
	{
		return false;
	}
	if (UDeliveryEventsComponent* Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>())
	{
		FDeliveryFact Delivered = MakeDeliveryFact(GetWorld(), DeliveryTags::CargoDelivered, Ship, OrderId,
			Order->GetCargoType(), Place, Location);
		Delivered.RuleResult = Order->GetRuleResult();
		Events->Publish(Delivered);
	}
	Board->Complete(OrderId);
	return true;
}
