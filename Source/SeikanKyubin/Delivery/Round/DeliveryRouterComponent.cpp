#include "Delivery/Round/DeliveryRouterComponent.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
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
	const TWeakObjectPtr<APawn> LaunchingShip = Ship;
	const TArray<FCargoItem> HeldItems = Hold->GetItems();
	for (const FCargoItem& Item : HeldItems)
	{
		if (!LaunchingShip.IsValid() || !IsValid(Hold) || !UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
		{
			break;
		}
		const FCargoItem* CurrentItem = Hold->FindItemOfOrder(Item.OrderId);
		UDeliveryOrder* Order = Board->FindOrder(Item.OrderId);
		const bool bRuleAllowsDelivery = Order && (!Order->GetRule() || Order->GetRule()->CanDeliver());
		const FDeliveryDestination* Target = bRuleAllowsDelivery && Order->GetState() == EOrderState::Carrying && Order->GetActiveShotId() == 0
			? Order->FindUnservedDestination(EDestinationKind::GateShot)
			: nullptr;
		if (!Target || !CurrentItem || CurrentItem->Id != Item.Id)
		{
			continue;
		}
		// The shot exists before the fact, so a visual that hears Cargo.Launched can already follow it.
		Order->ActiveShotId = CargoShots->Launch(Item.OrderId, Ship, Order->GetCargoType(), GateLocation, LaunchDirection, Target->Place);
		FDeliveryFact Launched = MakeDeliveryFact(GetWorld(), DeliveryTags::CargoLaunched, Ship, Item.OrderId,
			Order->GetCargoType(), Target->Place, GateLocation);
		Launched.ShotId = Order->ActiveShotId;
		Launched.CargoItemId = Item.Id;
		Events->Publish(Launched);
		bLaunched = true;
	}
	return bLaunched;
}

bool UDeliveryRouterComponent::ReportCargoImpact(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place,
	const FVector& ImpactLocation)
{
	return ServeAndComplete(EDestinationKind::GateShot, Ship, OrderId, Place, ImpactLocation);
}

bool UDeliveryRouterComponent::ReportLandedCargoShot(const FCargoShot& Shot, const FVector& ImpactLocation)
{
	APawn* Ship = Shot.Ship.Get();
	return Ship && ServeAndComplete(EDestinationKind::GateShot, Ship, Shot.OrderId, Shot.Target, ImpactLocation, Shot.ShotId);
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
	const FDeliveryPlaceRef& Place, const TOptional<FVector>& Location, uint64 ShotId)
{
	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	UDeliveryOrder* Order = Board ? Board->FindOrder(OrderId) : nullptr;
	const FDeliveryDestination* Destination = Order ? Order->FindUnservedDestination(Kind) : nullptr;
	if (!Destination || Destination->Place != Place)
	{
		return false;
	}
	if (const UCargoRule* Rule = Order->GetRule(); Rule && !Rule->CanDeliver())
	{
		return false;
	}
	if (Kind == EDestinationKind::ShipArrival && Destination->Kind == EDestinationKind::ShipArrivalOrGateShot)
	{
		const UCargoHoldComponent* Hold = Ship ? Ship->FindComponentByClass<UCargoHoldComponent>() : nullptr;
		if (!Hold || !Hold->FindItemOfOrder(OrderId))
		{
			return false;
		}
	}
	if (!Order->TryMarkDestinationServed(Kind, Place, ShotId))
	{
		return false;
	}
	// A Max Speed order can reach its target on the delivery frame. Average Speed only consumes timed samples.
	if (Ship)
	{
		SampleOrderObjective(*Ship, *Order);
	}
	if (UDeliveryEventsComponent* Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>())
	{
		FDeliveryFact Delivered = MakeDeliveryFact(GetWorld(), DeliveryTags::CargoDelivered, Ship, OrderId,
			Order->GetCargoType(), Place, Location);
		Delivered.RuleResult = Order->GetRuleResult();
		Delivered.DeliveryMethod = Kind;
		// The shot landed or the order met its speed target.
		Delivered.bPerfect = Kind == EDestinationKind::GateShot || Order->IsObjectiveAchieved();
		Events->Publish(Delivered);
	}
	Board->Complete(OrderId);
	return true;
}
