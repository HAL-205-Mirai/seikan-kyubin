#include "Stellar/PlanetVisualDefinition.h"

#include "Engine/StaticMesh.h"

TOptional<float> UPlanetVisualDefinition::LoadBodyRadiusCm() const
{
	TOptional<float> Radius;
	for (const FPlanetVisualLayer& Layer : Layers)
	{
		const UStaticMesh* Mesh = Layer.bEnabled ? Layer.Mesh.LoadSynchronous() : nullptr;
		if (Mesh)
		{
			Radius = FMath::Max(Radius.Get(0.f), static_cast<float>(Mesh->GetBounds().SphereRadius) * Layer.Scale);
		}
	}
	return Radius;
}
