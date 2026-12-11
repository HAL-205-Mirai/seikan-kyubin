#include "Cargo/CargoInstances.h"

#include "Components/InstancedStaticMeshComponent.h"

void CargoInstances::PrepareComponent(UInstancedStaticMeshComponent& Mesh)
{
	// The instances are written in world space, so the component stays at the world origin wherever its actor goes.
	Mesh.SetAbsolute(true, true, true);
	Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh.SetGenerateOverlapEvents(false);
	Mesh.SetCanEverAffectNavigation(false);
	Mesh.SetMobility(EComponentMobility::Movable);
	// The renderer takes an instance's motion from its previous transform; without it temporal upscaling smears the cargo.
	Mesh.SetHasPerInstancePrevTransforms(true);
}

void CargoInstances::Draw(UInstancedStaticMeshComponent& Mesh, const TArray<FTransform>& Transforms)
{
	if (Mesh.GetInstanceCount() != Transforms.Num())
	{
		Mesh.ClearInstances();
		Mesh.AddInstances(Transforms, false, true, false);
		// AddInstances leaves the previous transforms unsized; turning them off and on fills them from the new instances.
		Mesh.SetHasPerInstancePrevTransforms(false);
		Mesh.SetHasPerInstancePrevTransforms(true);
	}
	else if (!Transforms.IsEmpty())
	{
		TArray<FTransform> Previous;
		Previous.SetNum(Transforms.Num());
		for (int32 Index = 0; Index < Previous.Num(); ++Index)
		{
			Mesh.GetInstanceTransform(Index, Previous[Index], true);
		}
		// Not marked render-state dirty: that rebuilds the scene proxy and drops its motion history; a changed
		// instance transform already queues the instance update by itself.
		Mesh.BatchUpdateInstancesTransforms(0, Transforms, Previous, true, false);
	}
}
