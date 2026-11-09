#include "Stellar/StellarValidation.h"

#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitDistance.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

namespace StellarValidationPrivate
{
	void AddIssue(TArray<FStellarValidationIssue>& Issues, EStellarIssueSeverity Severity, const TCHAR* Kind, FName Id, const TCHAR* Reason)
	{
		FStellarValidationIssue& Issue = Issues.AddDefaulted_GetRef();
		Issue.Severity = Severity;
		Issue.Message = FString::Printf(TEXT("[%s %s] %s"), Kind, *Id.ToString(), Reason);
	}

	void AddError(FStellarBuildPlan& Plan, const TCHAR* Kind, FName Id, const TCHAR* Reason)
	{
		AddIssue(Plan.Issues, EStellarIssueSeverity::Error, Kind, Id, Reason);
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

	template <typename BaseType>
	bool LoadsConcreteClass(const TSoftClassPtr<BaseType>& Class)
	{
		const UClass* Loaded = Class.LoadSynchronous();
		return Loaded && Loaded->IsChildOf(BaseType::StaticClass()) && !Loaded->HasAnyClassFlags(CLASS_Abstract);
	}

	FOrbitCurve CurveOf(const FOrbitDefinition& Orbit)
	{
		return {StellarOrbitMath::OrbitLocalTransform(Orbit), Orbit.SemiMajorAxis, StellarOrbitMath::SemiMinorAxisOf(Orbit)};
	}

	TOptional<float> BaseRadiusOf(const FPlanetDefinition& Planet)
	{
		return APlanet::GetBaseRadiusCmFromClass(Planet.PlanetClass.LoadSynchronous());
	}
}

FStellarBuildPlan StellarValidation::BuildPlan(const UStellarSystemDefinition& Definition)
{
	using namespace StellarValidationPrivate;
	FStellarBuildPlan Plan;
	TSet<FName> SeenStarIds;
	for (int32 Index = 0; Index < Definition.Stars.Num(); ++Index)
	{
		const FStarDefinition& Star = Definition.Stars[Index];
		if (!AcceptId(Plan, SeenStarIds, TEXT("Star"), Star.StarId)) continue;
		if (!LoadsConcreteClass(Star.StarClass))
		{
			AddError(Plan, TEXT("Star"), Star.StarId, TEXT("StarClass is missing or is not a concrete star class."));
			continue;
		}
		if (Star.Scale <= 0.f)
		{
			AddError(Plan, TEXT("Star"), Star.StarId, TEXT("Scale must be > 0."));
			continue;
		}
		Plan.ValidStarIndices.Add(Index);
	}

	TSet<FName> SeenOrbitIds;
	TSet<FName> ValidOrbitIds;
	for (int32 Index = 0; Index < Definition.Orbits.Num(); ++Index)
	{
		const FOrbitDefinition& Orbit = Definition.Orbits[Index];
		if (!AcceptId(Plan, SeenOrbitIds, TEXT("Orbit"), Orbit.OrbitId)) continue;
		if (Orbit.SemiMajorAxis <= 0.f)
		{
			AddError(Plan, TEXT("Orbit"), Orbit.OrbitId, TEXT("SemiMajorAxis must be > 0."));
			continue;
		}
		if (Orbit.Shape == EStellarOrbitShape::Ellipse && Orbit.SemiMinorAxis <= 0.f)
		{
			AddError(Plan, TEXT("Orbit"), Orbit.OrbitId, TEXT("SemiMinorAxis must be > 0."));
			continue;
		}
		ValidOrbitIds.Add(Orbit.OrbitId);
		Plan.ValidOrbitIndices.Add(Index);
	}

	TSet<FName> SeenPlanetIds;
	for (int32 Index = 0; Index < Definition.Planets.Num(); ++Index)
	{
		const FPlanetDefinition& Planet = Definition.Planets[Index];
		if (!AcceptId(Plan, SeenPlanetIds, TEXT("Planet"), Planet.PlanetId)) continue;
		if (!ValidOrbitIds.Contains(Planet.OrbitId))
		{
			AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("OrbitId does not identify a valid orbit."));
			continue;
		}
		if (!LoadsConcreteClass(Planet.PlanetClass))
		{
			AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("PlanetClass is missing or is not a concrete planet class."));
			continue;
		}
		if (Planet.Scale <= 0.f)
		{
			AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("Scale must be > 0."));
			continue;
		}
		if (Planet.CollisionScale <= 0.f)
		{
			AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("CollisionScale must be > 0."));
			continue;
		}
		Plan.ValidPlanetIndices.Add(Index);
	}
	return Plan;
}

TArray<FStellarValidationIssue> StellarValidation::ValidateAll(const UStellarSystemDefinition& Definition)
{
	using namespace StellarValidationPrivate;
	const FStellarBuildPlan Plan = BuildPlan(Definition);
	TArray<FStellarValidationIssue> Issues = Plan.Issues;
	if (Definition.TimeScale < 0.f)
	{
		AddIssue(Issues, EStellarIssueSeverity::Error, TEXT("System"), Definition.GetFName(), TEXT("TimeScale must be >= 0; bodies stay still."));
	}
	if (Definition.Stars.IsEmpty())
	{
		AddIssue(Issues, EStellarIssueSeverity::Warning, TEXT("System"), Definition.GetFName(), TEXT("The system has no star."));
	}
	for (int32 Index : Plan.ValidOrbitIndices)
	{
		const FOrbitDefinition& Orbit = Definition.Orbits[Index];
		if (Orbit.Shape == EStellarOrbitShape::Ellipse && Orbit.SemiMinorAxis > Orbit.SemiMajorAxis)
		{
			AddIssue(Issues, EStellarIssueSeverity::Warning, TEXT("Orbit"), Orbit.OrbitId,
				TEXT("SemiMinorAxis is larger than SemiMajorAxis; the long axis lies along V."));
		}
	}
	for (int32 Index : Plan.ValidPlanetIndices)
	{
		const FPlanetDefinition& Planet = Definition.Planets[Index];
		if (Planet.SpinAxis.Size() < KINDA_SMALL_NUMBER)
		{
			AddIssue(Issues, EStellarIssueSeverity::Warning, TEXT("Planet"), Planet.PlanetId, TEXT("SpinAxis is zero; +Z is used."));
		}
		const TOptional<float> BaseRadius = BaseRadiusOf(Planet);
		if (!BaseRadius.IsSet())
		{
			AddIssue(Issues, EStellarIssueSeverity::Error, TEXT("Planet"), Planet.PlanetId,
				TEXT("PlanetClass has no verifiable radius; its VisualDefinition must select a visual with a mesh."));
		}
		else if (BaseRadius.GetValue() <= 0.f)
		{
			AddIssue(Issues, EStellarIssueSeverity::Error, TEXT("Planet"), Planet.PlanetId, TEXT("PlanetClass radius must be > 0."));
		}
	}
	return Issues;
}

TArray<FStellarPotentialCollision> StellarValidation::FindPotentialCollisions(const UStellarSystemDefinition& Definition)
{
	using namespace StellarValidationPrivate;
	struct FCheckedPlanet
	{
		const FPlanetDefinition* Planet;
		const FOrbitDefinition* Orbit;
		float CollisionRadiusCm;
	};

	TArray<FCheckedPlanet> Planets;
	for (int32 Index : BuildPlan(Definition).ValidPlanetIndices)
	{
		const FPlanetDefinition& Planet = Definition.Planets[Index];
		const TOptional<float> BaseRadius = BaseRadiusOf(Planet);
		if (!BaseRadius.IsSet() || BaseRadius.GetValue() <= 0.f) continue;
		const FOrbitDefinition* Orbit = Definition.Orbits.FindByPredicate(
			[&Planet](const FOrbitDefinition& Entry) { return Entry.OrbitId == Planet.OrbitId; });
		Planets.Add({&Planet, Orbit, BaseRadius.GetValue() * Planet.Scale * Planet.CollisionScale});
	}

	TArray<FStellarPotentialCollision> Collisions;
	TMap<TPair<FName, FName>, double> DistanceByOrbitPair;
	for (int32 I = 0; I < Planets.Num(); ++I)
	{
		for (int32 J = I + 1; J < Planets.Num(); ++J)
		{
			const FCheckedPlanet& A = Planets[I];
			const FCheckedPlanet& B = Planets[J];
			if (A.Orbit->OrbitId == B.Orbit->OrbitId) continue;
			const TPair<FName, FName> OrbitPair(A.Orbit->OrbitId, B.Orbit->OrbitId);
			const double* Cached = DistanceByOrbitPair.Find(OrbitPair);
			const double Distance = Cached ? *Cached : DistanceByOrbitPair.Add(OrbitPair,
				StellarOrbitDistance::MinimumDistance(CurveOf(*A.Orbit), CurveOf(*B.Orbit)).MinDistanceCm);
			const float Threshold = A.CollisionRadiusCm + B.CollisionRadiusCm + Definition.SafetyMarginCm;
			if (Distance > Threshold) continue;
			FStellarPotentialCollision& Collision = Collisions.AddDefaulted_GetRef();
			Collision.PlanetA = A.Planet->PlanetId;
			Collision.PlanetB = B.Planet->PlanetId;
			Collision.OrbitIdA = A.Orbit->OrbitId;
			Collision.OrbitIdB = B.Orbit->OrbitId;
			Collision.MinimumDistanceCm = static_cast<float>(Distance);
			Collision.CollisionThresholdCm = Threshold;
		}
	}
	Collisions.Sort([](const FStellarPotentialCollision& L, const FStellarPotentialCollision& R)
	{
		if (L.MinimumDistanceCm != R.MinimumDistanceCm) return L.MinimumDistanceCm < R.MinimumDistanceCm;
		return L.PlanetA != R.PlanetA ? L.PlanetA.LexicalLess(R.PlanetA) : L.PlanetB.LexicalLess(R.PlanetB);
	});
	return Collisions;
}
