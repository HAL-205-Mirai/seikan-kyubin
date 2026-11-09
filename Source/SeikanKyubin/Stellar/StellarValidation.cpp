#include "Stellar/StellarValidation.h"

#include "Stellar/StellarSystemDefinition.h"

namespace StellarValidationPrivate
{
	void AddError(FStellarBuildPlan& Plan, const TCHAR* Kind, FName Id, const TCHAR* Reason)
	{
		FStellarValidationIssue& Issue = Plan.Issues.AddDefaulted_GetRef();
		Issue.Message = FString::Printf(TEXT("[%s %s] %s"), Kind, *Id.ToString(), Reason);
	}

	bool AcceptId(FStellarBuildPlan& Plan, TSet<FName>& SeenIds, const TCHAR* Kind, FName Id)
	{
		if (Id.IsNone() || SeenIds.Contains(Id))
		{
			AddError(Plan, Kind, Id, TEXT("ID is missing or duplicates an earlier entry."));
			return false;
		}
		SeenIds.Add(Id);
		return true;
	}
}

FStellarBuildPlan StellarValidation::BuildPlan(const UStellarSystemDefinition& Definition)
{
	FStellarBuildPlan Plan;
	TSet<FName> SeenStarIds;
	for (int32 Index = 0; Index < Definition.Stars.Num(); ++Index)
	{
		const FStarDefinition& Star = Definition.Stars[Index];
		if (!StellarValidationPrivate::AcceptId(Plan, SeenStarIds, TEXT("Star"), Star.StarId)) continue;
		if (Star.StarClass.IsNull())
		{
			StellarValidationPrivate::AddError(Plan, TEXT("Star"), Star.StarId, TEXT("StarClass is missing."));
			continue;
		}
		Plan.ValidStarIndices.Add(Index);
	}

	TSet<FName> ValidOrbitIds;
	for (int32 Index = 0; Index < Definition.Orbits.Num(); ++Index)
	{
		const FOrbitDefinition& Orbit = Definition.Orbits[Index];
		if (StellarValidationPrivate::AcceptId(Plan, ValidOrbitIds, TEXT("Orbit"), Orbit.OrbitId))
		{
			Plan.ValidOrbitIndices.Add(Index);
		}
	}

	TSet<FName> SeenPlanetIds;
	for (int32 Index = 0; Index < Definition.Planets.Num(); ++Index)
	{
		const FPlanetDefinition& Planet = Definition.Planets[Index];
		if (!StellarValidationPrivate::AcceptId(Plan, SeenPlanetIds, TEXT("Planet"), Planet.PlanetId)) continue;
		if (!ValidOrbitIds.Contains(Planet.OrbitId))
		{
			StellarValidationPrivate::AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("OrbitId does not identify a valid orbit."));
			continue;
		}
		if (Planet.PlanetClass.IsNull())
		{
			StellarValidationPrivate::AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("PlanetClass is missing."));
			continue;
		}
		Plan.ValidPlanetIndices.Add(Index);
	}
	return Plan;
}
