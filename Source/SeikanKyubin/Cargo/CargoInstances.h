#pragma once

#include "CoreMinimal.h"

class UInstancedStaticMeshComponent;

/** How the ring and the cargo sources draw cargo: instances written in world space. */
namespace CargoInstances
{
	/** Makes Mesh draw world-space instances without collision. Call once, before the component is registered. */
	void PrepareComponent(UInstancedStaticMeshComponent& Mesh);

	/** Makes the instances of Mesh exactly Transforms, in world space. Cheap when only the transforms changed. */
	void Draw(UInstancedStaticMeshComponent& Mesh, const TArray<FTransform>& Transforms);
}
