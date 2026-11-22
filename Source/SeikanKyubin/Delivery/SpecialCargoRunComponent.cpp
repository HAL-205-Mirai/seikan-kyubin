#include "Delivery/SpecialCargoRunComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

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
	RemoveCarriedCargo();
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
	const UDeliveryOrder* Order = Board->FindOrder(CurrentOrderId);
	if (Order && Order->GetState() == EOrderState::Carrying)
	{
		Board->ReturnToOffered(CurrentOrderId, BoundShip.Get());
	}
	else if (ADeliverySite* Site = CurrentSite.Get())
	{
		Site->ForgetShipLocation();
	}
}

void USpecialCargoRunComponent::HandleFact(const FDeliveryFact& Fact)
{
	const UDeliveryOrder* Order = Board->FindOrder(Fact.OrderId);
	if (Fact.Type == DeliveryTags::OrderOffered)
	{
		CurrentOrderId = Fact.OrderId;
		UE_LOG(LogSpecialCargo, Log, TEXT("New run: pick up at %s, deliver to %s"),
			*Fact.Place.PlanetId.ToString(), *Order->GetDestinations()[0].Place.PlanetId.ToString());
		SpawnSite(EDeliverySitePurpose::Pickup, Fact.OrderId, Fact.Place);
	}
	else if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		DestroySite();
		if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(Fact.Ship.Get()))
		{
			AttachCarriedCargo(*Ship, *Order);
		}
		const FDeliveryPlaceRef& Dropoff = Order->GetDestinations()[0].Place;
		UE_LOG(LogSpecialCargo, Log, TEXT("Picked up at %s; deliver to %s"),
			*Fact.Place.PlanetId.ToString(), *Dropoff.PlanetId.ToString());
		SpawnSite(EDeliverySitePurpose::Dropoff, Fact.OrderId, Dropoff);
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		RemoveCarriedCargo();
		const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(Fact.Ship.Get());
		if (USKKBScoreComponent* Score = Ship ? Ship->GetScoreComponent() : nullptr)
		{
			Score->NotifyDelivery();
		}
		DestroySite();
		UE_LOG(LogSpecialCargo, Log, TEXT("Delivered to %s"), *Fact.Place.PlanetId.ToString());
	}
	else if (Fact.Type == DeliveryTags::OrderCompleted)
	{
		CurrentOrderId = FOrderId();
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		RemoveCarriedCargo();
		DestroySite();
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

APlanet* USpecialCargoRunComponent::FindPlanet(const FDeliveryPlaceRef& Place) const
{
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		if (It->Definition && It->Definition->GetFName() == Place.SystemId)
		{
			if (APlanet* Planet = It->FindPlanet(Place.PlanetId))
			{
				return Planet;
			}
		}
	}
	return nullptr;
}

void USpecialCargoRunComponent::SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId, const FDeliveryPlaceRef& Place)
{
	APlanet* Planet = FindPlanet(Place);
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
	CurrentSite = Site;
}

void USpecialCargoRunComponent::DestroySite()
{
	if (ADeliverySite* Site = CurrentSite.Get())
	{
		Site->Destroy();
	}
	CurrentSite.Reset();
}

void USpecialCargoRunComponent::AttachCarriedCargo(ASKKBShipPawn& Ship, const UDeliveryOrder& Order)
{
	RemoveCarriedCargo();
	const UCargoTypeDefinition* CargoType = Order.GetCargoType();
	UStaticMesh* Mesh = CargoType ? CargoType->Look.Mesh.LoadSynchronous() : nullptr;
	if (!Mesh)
	{
		return;
	}
	const FCarriedCargoLook& Look = CargoType->Look;
	UStaticMeshComponent* Cargo = NewObject<UStaticMeshComponent>(&Ship);
	Cargo->SetStaticMesh(Mesh);
	if (UMaterialInterface* Material = Look.Material.LoadSynchronous())
	{
		for (int32 Slot = 0; Slot < Cargo->GetNumMaterials(); ++Slot)
		{
			Cargo->SetMaterial(Slot, Material);
		}
	}
	Cargo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cargo->SetGenerateOverlapEvents(false);
	Cargo->SetupAttachment(Ship.GetVisualRoot());
	Cargo->SetRelativeLocation(Look.RelativeOffset);
	Cargo->SetRelativeScale3D(Look.Scale);
	Cargo->RegisterComponent();
	CarriedCargo = Cargo;
}

void USpecialCargoRunComponent::RemoveCarriedCargo()
{
	if (UStaticMeshComponent* Cargo = CarriedCargo.Get())
	{
		Cargo->DestroyComponent();
	}
	CarriedCargo.Reset();
}
