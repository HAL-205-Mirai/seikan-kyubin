#include "Delivery/SpecialCargoRunComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/SpecialCargoRun.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY(LogSpecialCargo);

namespace SpecialCargoRunComponentPrivate
{
	const TCHAR* CarriedCubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FVector CarriedCubeOffsetCm(0.0, 0.0, 200.0);
}

USpecialCargoRunComponent::USpecialCargoRunComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(SpecialCargoRunComponentPrivate::CarriedCubeMeshPath);
	CarriedCubeMesh = CubeFinder.Object;
}

void USpecialCargoRunComponent::BeginPlay()
{
	Super::BeginPlay();

	Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	Router = GetOwner()->FindComponentByClass<UDeliveryRouterComponent>();
	FactHandle = Events->OnFact.AddUObject(this, &USpecialCargoRunComponent::HandleFact);

	Stream.GenerateNewSeed();
	OfferNextOrder();
}

void USpecialCargoRunComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Events->OnFact.Remove(FactHandle);
	BindToShip(nullptr);
	DestroySite();
	RemoveCarriedCube();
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
	if (!CurrentOrderId.IsValid())
	{
		OfferNextOrder();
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
			AttachCarriedCube(*Ship);
		}
		const FDeliveryPlaceRef& Dropoff = Order->GetDestinations()[0].Place;
		UE_LOG(LogSpecialCargo, Log, TEXT("Picked up at %s; deliver to %s"),
			*Fact.Place.PlanetId.ToString(), *Dropoff.PlanetId.ToString());
		SpawnSite(EDeliverySitePurpose::Dropoff, Fact.OrderId, Dropoff);
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		RemoveCarriedCube();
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
		OfferNextOrder();
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		RemoveCarriedCube();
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

void USpecialCargoRunComponent::OfferNextOrder()
{
	const UStellarSystemDefinition* Definition = HomeSystem.LoadSynchronous();
	TArray<APlanet*> Candidates;
	if (Definition)
	{
		for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
		{
			if (It->Definition != Definition)
			{
				continue;
			}
			for (const TPair<FName, TObjectPtr<APlanet>>& Entry : It->GetPlanets())
			{
				if (IsValid(Entry.Value) && Entry.Value->CanCapture())
				{
					Candidates.Add(Entry.Value);
				}
			}
		}
	}

	const TOptional<FSpecialCargoPair> Pair = SpecialCargoRun::PickDistinctPair(Candidates.Num(), Stream);
	if (!Pair)
	{
		if (!bWarnedNoPlanets)
		{
			bWarnedNoPlanets = true;
			UE_LOG(LogSpecialCargo, Warning, TEXT("Home system '%s' has %d capturable planets in this world; the run needs 2"),
				*HomeSystem.ToString(), Candidates.Num());
		}
		return;
	}

	const FName SystemId = Definition->GetFName();
	FDeliveryDestination Destination;
	Destination.Kind = EDestinationKind::ShipArrival;
	Destination.Place = { SystemId, Candidates[Pair->DeliveryIndex]->PlanetId };
	Board->Add({ SystemId, Candidates[Pair->PickupIndex]->PlanetId }, Destination);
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

void USpecialCargoRunComponent::AttachCarriedCube(ASKKBShipPawn& Ship)
{
	RemoveCarriedCube();
	UStaticMeshComponent* Cube = NewObject<UStaticMeshComponent>(&Ship);
	Cube->SetStaticMesh(CarriedCubeMesh);
	Cube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cube->SetGenerateOverlapEvents(false);
	Cube->SetupAttachment(Ship.GetVisualRoot());
	Cube->SetRelativeLocation(SpecialCargoRunComponentPrivate::CarriedCubeOffsetCm);
	Cube->RegisterComponent();
	CarriedCube = Cube;
}

void USpecialCargoRunComponent::RemoveCarriedCube()
{
	if (UStaticMeshComponent* Cube = CarriedCube.Get())
	{
		Cube->DestroyComponent();
	}
	CarriedCube.Reset();
}
