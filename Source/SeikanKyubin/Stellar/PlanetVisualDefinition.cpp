#include "Stellar/PlanetVisualDefinition.h"

#include "Engine/StaticMesh.h"

TOptional<FBoxSphereBounds> UPlanetVisualDefinition::LoadMeshBounds() const
{
	const UStaticMesh* Mesh = PrimaryMesh.LoadSynchronous();
	return Mesh ? TOptional<FBoxSphereBounds>(Mesh->GetBounds()) : TOptional<FBoxSphereBounds>();
}
