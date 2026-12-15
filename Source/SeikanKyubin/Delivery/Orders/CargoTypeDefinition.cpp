#include "Delivery/Orders/CargoTypeDefinition.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

UStaticMeshComponent* FCarriedCargoLook::NewMeshComponent(AActor& Owner) const
{
	UStaticMesh* StaticMesh = Mesh.LoadSynchronous();
	if (!StaticMesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Owner);
	Component->SetStaticMesh(StaticMesh);
	if (UMaterialInterface* Override = Material.LoadSynchronous())
	{
		for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
		{
			Component->SetMaterial(Slot, Override);
		}
	}
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	return Component;
}

void FCarriedCargoLook::DestroyMeshComponent(UStaticMeshComponent* Mesh)
{
	if (!IsValid(Mesh))
	{
		return;
	}
	TArray<USceneComponent*> Children;
	Mesh->GetChildrenComponents(true, Children);
	for (USceneComponent* Child : Children)
	{
		Child->DestroyComponent();
	}
	Mesh->DestroyComponent();
}
