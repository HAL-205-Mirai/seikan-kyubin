#include "Delivery/SpecialCargoRunComponent.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

DEFINE_LOG_CATEGORY(LogSpecialCargo);

USpecialCargoRunComponent::USpecialCargoRunComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void USpecialCargoRunComponent::BeginPlay()
{
	Super::BeginPlay();

	Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	Router = GetOwner()->FindComponentByClass<UDeliveryRouterComponent>();
	FactHandle = Events->OnFact.AddUObject(this, &USpecialCargoRunComponent::HandleFact);
}

void USpecialCargoRunComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Events->OnFact.Remove(FactHandle);
	BindToShip(nullptr);
	DestroyAllSites();
	Super::EndPlay(EndPlayReason);
}

void USpecialCargoRunComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	if (Ship != BoundShip.Get())
	{
		BindToShip(Ship);
	}
}

void USpecialCargoRunComponent::HandleShipReset()
{
	for (const TWeakObjectPtr<ADeliverySite>& Site : Sites)
	{
		if (Site.IsValid())
		{
			Site->ForgetShipLocation();
		}
	}
}

void USpecialCargoRunComponent::HandleFact(const FDeliveryFact& Fact)
{
	const UDeliveryOrder* Order = Board->FindOrder(Fact.OrderId);
	if (Fact.Type == DeliveryTags::OrderOffered)
	{
		UE_LOG(LogSpecialCargo, Log, TEXT("Offered: pick up at %s, deliver to %s"),
			*Fact.Place.PlanetId.ToString(), Order ? *Order->GetDestinations()[0].Place.PlanetId.ToString() : TEXT("?"));
		ShowPickupSites();
	}
	else if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		if (!Order || Order->GetState() != EOrderState::Carrying || Order->GetActiveShotId() != 0 || Order->AreAllDestinationsServed())
		{
			return;
		}
		DismissSiteOf(Fact.OrderId, EDeliverySiteDismissal::Success);
		DismissAllSites(EDeliverySiteDismissal::Dropped);
		const UCargoRule* Rule = Order->GetRule();
		if (Rule && !Rule->CanDeliver())
		{
			UE_LOG(LogSpecialCargo, Log, TEXT("Picked up at %s; the destination stays hidden until the cargo rule is met"),
				*Fact.Place.PlanetId.ToString());
			return;
		}
		const FDeliveryDestination& Destination = Order->GetDestinations()[0];
		if (Destination.SupportsDeliveryMethod(EDestinationKind::ShipArrival))
		{
			UE_LOG(LogSpecialCargo, Log, TEXT("Picked up at %s; deliver to %s"),
				*Fact.Place.PlanetId.ToString(), *Destination.Place.PlanetId.ToString());
			SpawnSite(EDeliverySitePurpose::Dropoff, Fact.OrderId, Destination.Place);
		}
		else
		{
			UE_LOG(LogSpecialCargo, Log, TEXT("Picked up at %s; fly through the shooting gate to send it to %s"),
				*Fact.Place.PlanetId.ToString(), *Destination.Place.PlanetId.ToString());
		}
	}
	else if (Fact.Type == DeliveryTags::OrderRuleSatisfied)
	{
		if (!Order || Order->GetState() != EOrderState::Carrying || Order->GetActiveShotId() != 0 || Order->AreAllDestinationsServed())
		{
			return;
		}
		const FDeliveryDestination& Destination = Order->GetDestinations()[0];
		if (Destination.SupportsDeliveryMethod(EDestinationKind::ShipArrival))
		{
			UE_LOG(LogSpecialCargo, Log, TEXT("Cargo rule met; deliver to %s"), *Destination.Place.PlanetId.ToString());
			SpawnSite(EDeliverySitePurpose::Dropoff, Fact.OrderId, Destination.Place);
		}
	}
	else if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		if (!Order || Fact.ShotId == 0 || Order->GetActiveShotId() != Fact.ShotId)
		{
			return;
		}
		DismissSiteOf(Fact.OrderId, EDeliverySiteDismissal::Dropped);
		UE_LOG(LogSpecialCargo, Log, TEXT("Launched through the shooting gate to %s"), *Fact.Place.PlanetId.ToString());
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		DismissSiteOf(Fact.OrderId, EDeliverySiteDismissal::Success);
		UE_LOG(LogSpecialCargo, Log, TEXT("Delivered to %s"), *Fact.Place.PlanetId.ToString());
	}
	else if (Fact.Type == DeliveryTags::OrderCompleted)
	{
		ShowPickupSites();
	}
	else if (Fact.Type == DeliveryTags::OrderWithdrawn)
	{
		DismissSiteOf(Fact.OrderId, EDeliverySiteDismissal::Dropped);
		UE_LOG(LogSpecialCargo, Log, TEXT("Order withdrawn at the round's end"));
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		if (!Order || Order->GetState() != EOrderState::Offered)
		{
			return;
		}
		DismissSiteOf(Fact.OrderId, EDeliverySiteDismissal::Dropped);
		UE_LOG(LogSpecialCargo, Log, TEXT("Dropped; pick up again at %s"), *Fact.Place.PlanetId.ToString());
		ShowPickupSites();
	}
}

void USpecialCargoRunComponent::BindToShip(ASKKBShipPawn* Ship)
{
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &USpecialCargoRunComponent::HandleShipReset);
	}
	BoundShip = Ship;
	if (Ship)
	{
		Ship->OnReset.AddDynamic(this, &USpecialCargoRunComponent::HandleShipReset);
	}
	HandleShipReset();
}

void USpecialCargoRunComponent::SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId, const FDeliveryPlaceRef& Place)
{
	APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Place.SystemId, Place.PlanetId);
	if (!Planet)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADeliverySite* Site = GetWorld()->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(),
		FTransform(Planet->GetActorLocation()), Params);
	Site->Initialize(Purpose, Planet->GetCaptureRadius(), OrderId, Place, Board, Router);
	Site->AttachToActor(Planet, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Site->Appear(Planet->GetBodyRadiusCm());
	Sites.Add(Site);
}

void USpecialCargoRunComponent::ShowPickupSites()
{
	const TArray<TObjectPtr<UDeliveryOrder>>& Orders = Board->GetOrders();
	if (Orders.ContainsByPredicate([](const UDeliveryOrder* Order) { return Order->GetState() == EOrderState::Carrying; }))
	{
		return;
	}
	Sites.RemoveAll([](const TWeakObjectPtr<ADeliverySite>& Site) { return !Site.IsValid(); });
	for (const UDeliveryOrder* Order : Orders)
	{
		const bool bHasSite = Sites.ContainsByPredicate([Order](const TWeakObjectPtr<ADeliverySite>& Site)
		{
			return Site->GetOrderId() == Order->GetId();
		});
		if (Order->GetState() == EOrderState::Offered && !bHasSite)
		{
			SpawnSite(EDeliverySitePurpose::Pickup, Order->GetId(), Order->GetPickupPlace());
		}
	}
}

void USpecialCargoRunComponent::DismissSiteOf(FOrderId OrderId, EDeliverySiteDismissal Kind)
{
	const int32 Index = Sites.IndexOfByPredicate([OrderId](const TWeakObjectPtr<ADeliverySite>& Site)
	{
		return Site.IsValid() && Site->GetOrderId() == OrderId;
	});
	if (Index != INDEX_NONE)
	{
		Sites[Index]->Dismiss(Kind);
		Sites.RemoveAt(Index);
	}
}

void USpecialCargoRunComponent::DismissAllSites(EDeliverySiteDismissal Kind)
{
	for (const TWeakObjectPtr<ADeliverySite>& Site : Sites)
	{
		if (Site.IsValid())
		{
			Site->Dismiss(Kind);
		}
	}
	Sites.Reset();
}

void USpecialCargoRunComponent::DestroyAllSites()
{
	for (const TWeakObjectPtr<ADeliverySite>& Site : Sites)
	{
		if (Site.IsValid())
		{
			Site->Destroy();
		}
	}
	Sites.Reset();
}
