#include "Delivery/Ship/CarriedCargoVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CarriedCargoMotion.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Engine/StaticMesh.h"
#include "FlightShipPawn.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/StellarSystemActor.h"

UCarriedCargoVisualComponent::UCarriedCargoVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The ship's body moves in async physics; the lag reads it after that sync, or it trails a frame and jitters.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UCarriedCargoVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	// The lag reads this frame's bank and pitch, so it ticks after the ship.
	AddTickPrerequisiteActor(GetOwner());
}

void UCarriedCargoVisualComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceCarryMotion(DeltaTime);
}

void UCarriedCargoVisualComponent::AdvanceCarryMotion(const float DeltaSeconds)
{
	CarryElapsedS += DeltaSeconds;
	const AActor* Owner = GetOwner();
	const UCargoHandoverMotionComponent* Handover = Owner->FindComponentByClass<UCargoHandoverMotionComponent>();
	const bool bHandoverOwnsTheMeshes = Handover && Handover->IsPlaying();
	const float ShipSpeedCmS = Owner->GetVelocity().Size();
	const FQuat FlightDirection = Owner->GetRootComponent()->GetComponentQuat();
	for (TPair<int32, FCarriedCargoMesh>& Entry : CargoByItem)
	{
		FCarriedCargoMesh& Carried = Entry.Value;
		const UCarriedCargoMotion* Motion = Carried.Type ? Carried.Type->CarryMotion : nullptr;
		if (!Motion || !Carried.Mesh)
		{
			continue;
		}
		if (bHandoverOwnsTheMeshes)
		{
			Carried.RollDeg.Reset();
			continue;
		}
		const USceneComponent* Model = Carried.Mesh->GetAttachParent();
		const float FloatShare = CarriedCargoMotion::GetFloatShare(*Motion, ShipSpeedCmS);
		const FVector Centre = Model->GetComponentLocation();
		const FQuat FollowedModel = CarriedCargoMotion::FollowRoll(*Motion, Carried.RollDeg, FlightDirection, Model->GetComponentQuat(), DeltaSeconds);
		const FVector Place = Centre + FollowedModel.RotateVector(
			CarriedCargoMotion::GetPlaceOnShip(*Motion, Carried.Type->Look.RelativeOffset, FloatShare));
		const FVector Bob = (Place - Centre).GetSafeNormal() * CarriedCargoMotion::GetBobCm(*Motion, FloatShare, CarryElapsedS);
		const FVector2D SwayDeg = CarriedCargoMotion::GetSwayDeg(*Motion, FloatShare, CarryElapsedS);
		Carried.Mesh->SetWorldLocationAndRotation(Place + Bob, FollowedModel * FRotator(SwayDeg.X, 0.0, SwayDeg.Y).Quaternion());
	}
}

void UCarriedCargoVisualComponent::AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At)
{
	const UCargoTypeDefinition* CargoType = Item.Type;
	UStaticMesh* Mesh = CargoType ? CargoType->Look.Mesh.LoadSynchronous() : nullptr;
	if (!Mesh)
	{
		return;
	}
	AActor* Owner = GetOwner();
	const FCarriedCargoLook& Look = CargoType->Look;
	UStaticMeshComponent* Cargo = NewObject<UStaticMeshComponent>(Owner);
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
	const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(Owner);
	Cargo->SetupAttachment(Ship ? Ship->GetVisualRoot() : Owner->GetRootComponent());
	Cargo->SetRelativeLocation(Look.RelativeOffset);
	Cargo->SetRelativeScale3D(Look.Scale);
	if (const ASKKBShipPawn* LitShip = Cast<ASKKBShipPawn>(Owner))
	{
		// The ship's light rig lights a channel of its own; the cargo takes the model's channels to be lit like it.
		Cargo->LightingChannels = LitShip->GetShipModel()->LightingChannels;
	}
	Cargo->RegisterComponent();
	DestroyMeshOfItem(Item.Id);
	CargoByItem.Add(Item.Id.Value, FCarriedCargoMesh{ Cargo, CargoType, Item.OrderId });
	PlayHandoverMotion(CargoType->PickupMotion, Cargo, At);
}

void UCarriedCargoVisualComponent::DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At)
{
	if (Reason == ECargoDetachReason::Dropped || Reason == ECargoDetachReason::Launched)
	{
		if (UCargoHandoverMotionComponent* Motion = GetOwner()->FindComponentByClass<UCargoHandoverMotionComponent>())
		{
			Motion->Cancel();
		}
		if (Reason == ECargoDetachReason::Dropped || !HandMeshToCargoShotVisual(ItemId))
		{
			DestroyMeshOfItem(ItemId);
		}
		return;
	}
	const FCarriedCargoMesh* Carried = CargoByItem.Find(ItemId.Value);
	if (Carried && Carried->Mesh && Carried->Type && PlayHandoverMotion(Carried->Type->DeliveryMotion, Carried->Mesh, At))
	{
		CargoByItem.Remove(ItemId.Value);
		return;
	}
	DestroyMeshOfItem(ItemId);
}

void UCarriedCargoVisualComponent::DestroyMeshOfItem(FCargoItemId ItemId)
{
	FCarriedCargoMesh Carried;
	if (CargoByItem.RemoveAndCopyValue(ItemId.Value, Carried) && Carried.Mesh)
	{
		Carried.Mesh->DestroyComponent();
	}
}

bool UCarriedCargoVisualComponent::HandMeshToCargoShotVisual(FCargoItemId ItemId)
{
	const ASKKBGameState* GameState = GetWorld()->GetGameState<ASKKBGameState>();
	UCargoShotVisualComponent* ShotVisual = GameState ? GameState->GetCargoShotVisual() : nullptr;
	FCarriedCargoMesh Carried;
	if (!ShotVisual || !CargoByItem.RemoveAndCopyValue(ItemId.Value, Carried) || !Carried.Mesh)
	{
		return false;
	}
	ShotVisual->AdoptCargoMesh(Carried.OrderId, Carried.Mesh, GetOwner()->GetVelocity());
	return true;
}

bool UCarriedCargoVisualComponent::PlayHandoverMotion(const USpinHandoverMotion* Motion, UStaticMeshComponent* Mesh,
	const FDeliveryPlaceRef& At) const
{
	UCargoHandoverMotionComponent* MotionComponent = GetOwner()->FindComponentByClass<UCargoHandoverMotionComponent>();
	APlanet* Planet = Motion && MotionComponent ? AStellarSystemActor::FindPlanetInWorld(GetWorld(), At.SystemId, At.PlanetId) : nullptr;
	if (!Planet)
	{
		return false;
	}
	MotionComponent->Play(*Motion, Mesh, Planet);
	return true;
}

void UCarriedCargoVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TPair<int32, FCarriedCargoMesh>& Entry : CargoByItem)
	{
		if (Entry.Value.Mesh)
		{
			Entry.Value.Mesh->DestroyComponent();
		}
	}
	CargoByItem.Reset();
	Super::EndPlay(EndPlayReason);
}
