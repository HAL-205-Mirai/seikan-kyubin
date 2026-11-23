#include "Delivery/Ship/CarriedCargoVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Engine/StaticMesh.h"
#include "FlightShipPawn.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

void UCarriedCargoVisualComponent::AttachCargo(const FCargoItem& Item)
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
	Cargo->RegisterComponent();
	DetachCargo(Item.Id);
	MeshByItem.Add(Item.Id.Value, Cargo);
}

void UCarriedCargoVisualComponent::DetachCargo(FCargoItemId ItemId)
{
	TObjectPtr<UStaticMeshComponent> Cargo;
	if (MeshByItem.RemoveAndCopyValue(ItemId.Value, Cargo) && Cargo)
	{
		Cargo->DestroyComponent();
	}
}

void UCarriedCargoVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TPair<int32, TObjectPtr<UStaticMeshComponent>>& Entry : MeshByItem)
	{
		if (Entry.Value)
		{
			Entry.Value->DestroyComponent();
		}
	}
	MeshByItem.Reset();
	Super::EndPlay(EndPlayReason);
}
