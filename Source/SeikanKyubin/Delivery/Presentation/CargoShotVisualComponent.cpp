#include "Delivery/Presentation/CargoShotVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

UCargoShotVisualComponent::UCargoShotVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCargoShotVisualComponent::Refresh()
{
	const UCargoShotComponent* Shots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	TSet<int32> LiveOrders;
	if (Shots)
	{
		for (const FCargoShot& Shot : Shots->GetShots())
		{
			LiveOrders.Add(Shot.OrderId.Value);
			TObjectPtr<UStaticMeshComponent>* Existing = MeshByOrder.Find(Shot.OrderId.Value);
			UStaticMeshComponent* Mesh = Existing ? Existing->Get() : CreateMesh(Shot);
			if (!Mesh)
			{
				continue;
			}
			MeshByOrder.Add(Shot.OrderId.Value, Mesh);
			const FVector Target = Shots->GetTargetLocation(Shot);
			const FVector Direction = (Target - Shot.StartLocation).GetSafeNormal();
			const FVector Location = FMath::Lerp(Shot.StartLocation, Target, Shot.GetAlpha());
			Mesh->SetWorldLocationAndRotation(Location, Direction.IsZero() ? FQuat::Identity : Direction.ToOrientationQuat());
		}
	}

	for (auto It = MeshByOrder.CreateIterator(); It; ++It)
	{
		if (!LiveOrders.Contains(It.Key()))
		{
			if (It.Value())
			{
				It.Value()->DestroyComponent();
			}
			It.RemoveCurrent();
		}
	}
}

UStaticMeshComponent* UCargoShotVisualComponent::CreateMesh(const FCargoShot& Shot) const
{
	const UCargoTypeDefinition* CargoType = Shot.CargoType;
	UStaticMesh* StaticMesh = CargoType ? CargoType->Look.Mesh.LoadSynchronous() : nullptr;
	if (!StaticMesh)
	{
		return nullptr;
	}
	const FCarriedCargoLook& Look = CargoType->Look;
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
	Mesh->SetStaticMesh(StaticMesh);
	if (UMaterialInterface* Material = Look.Material.LoadSynchronous())
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, Material);
		}
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->RegisterComponent();
	Mesh->SetWorldScale3D(Look.Scale);
	return Mesh;
}

void UCargoShotVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TPair<int32, TObjectPtr<UStaticMeshComponent>>& Entry : MeshByOrder)
	{
		if (Entry.Value)
		{
			Entry.Value->DestroyComponent();
		}
	}
	MeshByOrder.Reset();
	Super::EndPlay(EndPlayReason);
}

void UCargoShotVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}
