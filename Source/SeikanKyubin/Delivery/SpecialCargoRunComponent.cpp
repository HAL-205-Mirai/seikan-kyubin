#include "Delivery/SpecialCargoRunComponent.h"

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
	DestroySite();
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
	if (ADeliverySite* Site = CurrentSite.Get())
	{
		Site->ForgetShipLocation();
	}
}

void USpecialCargoRunComponent::HandleFact(const FDeliveryFact& Fact)
{
	if (Fact.Type != DeliveryTags::OrderOffered && Fact.OrderId != CurrentOrderId)
	{
		return;
	}
	const UDeliveryOrder* Order = Board->FindOrder(Fact.OrderId);
	if (Fact.Type == DeliveryTags::OrderOffered)
	{
		if (!Order || Order->GetState() != EOrderState::Offered)
		{
			return;
		}
		DestroySite();
		CurrentOrderId = Fact.OrderId;
		UE_LOG(LogSpecialCargo, Log, TEXT("New run: pick up at %s, deliver to %s"),
			*Fact.Place.PlanetId.ToString(), *Order->GetDestinations()[0].Place.PlanetId.ToString());
		SpawnSite(EDeliverySitePurpose::Pickup, Fact.OrderId, Fact.Place);
	}
	else if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		if (!Order || Order->GetState() != EOrderState::Carrying || Order->GetActiveShotId() != 0 || Order->AreAllDestinationsServed())
		{
			return;
		}
		DismissSite(EDeliverySiteDismissal::Success);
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
	else if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		if (!Order || Fact.ShotId == 0 || Order->GetActiveShotId() != Fact.ShotId)
		{
			return;
		}
		DismissSite(EDeliverySiteDismissal::Dropped);
		UE_LOG(LogSpecialCargo, Log, TEXT("Launched through the shooting gate to %s"), *Fact.Place.PlanetId.ToString());
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		DismissSite(EDeliverySiteDismissal::Success);
		UE_LOG(LogSpecialCargo, Log, TEXT("Delivered to %s"), *Fact.Place.PlanetId.ToString());
	}
	else if (Fact.Type == DeliveryTags::OrderCompleted)
	{
		CurrentOrderId = FOrderId();
	}
	else if (Fact.Type == DeliveryTags::OrderWithdrawn)
	{
		DismissSite(EDeliverySiteDismissal::Dropped);
		CurrentOrderId = FOrderId();
		UE_LOG(LogSpecialCargo, Log, TEXT("Order withdrawn at the round's end"));
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		if (!Order || Order->GetState() != EOrderState::Offered)
		{
			return;
		}
		DismissSite(EDeliverySiteDismissal::Dropped);
		UE_LOG(LogSpecialCargo, Log, TEXT("Dropped; pick up again at %s"), *Fact.Place.PlanetId.ToString());
		SpawnSite(EDeliverySitePurpose::Pickup, Fact.OrderId, Fact.Place);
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
	CurrentSite = Site;
}

void USpecialCargoRunComponent::DismissSite(EDeliverySiteDismissal Kind)
{
	if (ADeliverySite* Site = CurrentSite.Get())
	{
		Site->Dismiss(Kind);
	}
	CurrentSite.Reset();
}

void USpecialCargoRunComponent::DestroySite()
{
	if (ADeliverySite* Site = CurrentSite.Get())
	{
		Site->Destroy();
	}
	CurrentSite.Reset();
}
