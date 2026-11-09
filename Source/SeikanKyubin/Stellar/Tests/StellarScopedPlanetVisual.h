#pragma once

#include "CoreMinimal.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "UObject/StrongObjectPtr.h"

// Gives APlanet's class defaults a visual with the mesh, so APlanet::StaticClass() has a verifiable radius.
struct FStellarScopedPlanetVisual
{
	explicit FStellarScopedPlanetVisual(UStaticMesh* Mesh)
		: Visual(NewObject<UPlanetVisualDefinition>())
		, VisualScope(GetMutableDefault<APlanet>()->VisualDefinition, Visual.Get())
		, VisualIdScope(GetMutableDefault<APlanet>()->VisualId, TEXT("visual-0"))
	{
		Visual->Visuals.AddDefaulted_GetRef().Mesh = Mesh;
		Visual->AssignMissingIds();
	}

	TStrongObjectPtr<UPlanetVisualDefinition> Visual;
	TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope;
	TGuardValue<FName> VisualIdScope;
};
