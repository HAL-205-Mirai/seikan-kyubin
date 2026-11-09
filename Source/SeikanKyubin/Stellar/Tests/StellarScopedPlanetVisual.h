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

	// A spawned native actor does not copy runtime edits of its class defaults, so set the visual on the instance too.
	void ApplyTo(APlanet& Planet) const
	{
		Planet.VisualDefinition = Visual.Get();
		Planet.VisualId = TEXT("visual-0");
	}

	TStrongObjectPtr<UPlanetVisualDefinition> Visual;
	TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope;
	TGuardValue<FName> VisualIdScope;
};
