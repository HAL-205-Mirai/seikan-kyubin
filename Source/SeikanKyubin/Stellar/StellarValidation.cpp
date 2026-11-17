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
		return APlanet::GetBaseRadiusCmFromClass(Planet.PlanetClass.LoadSynchronous(), Planet.VisualId);
	}

	TOptional<float> BaseRadiusOf(const FStarDefinition& Star)
	{
		return AStar::GetBaseRadiusCmFromClass(Star.StarClass.LoadSynchronous());
	}

	float EffectiveSpeedDegS(const UStellarSystemDefinition& Definition, const float SpeedDegS)
	{
		return SpeedDegS * FMath::Max(Definition.TimeScale, 0.f);
	}

	// On one orbit, planets at different speeds meet sooner or later; at one speed their phase gap never changes.
	double SharedOrbitDistanceCm(const UStellarSystemDefinition& Definition, const FOrbitDefinition& Orbit,
		const FPlanetDefinition& A, const FPlanetDefinition& B)
	{
		if (!FMath::IsNearlyEqual(EffectiveSpeedDegS(Definition, A.OrbitalSpeedDegS), EffectiveSpeedDegS(Definition, B.OrbitalSpeedDegS))) return 0.0;
		return StellarOrbitDistance::MinimumDistanceAtPhaseGap(CurveOf(Orbit), B.InitialPhaseDeg - A.InitialPhaseDeg);
	}

	// A moving star circles the system's Z axis through its initial location; a still star is a point there.
	FOrbitCurve StarPathOf(const UStellarSystemDefinition& Definition, const FStarDefinition& Star)
	{
		const FVector Start = Star.InitialTransform.GetLocation();
		if (EffectiveSpeedDegS(Definition, Star.Motion.OrbitalSpeedDegS) == 0.f)
		{
			return {FTransform(Start), 0.0, 0.0};
		}
		const double Radius = Start.Size2D();
		const FRotator TowardsStart(0.0, FMath::RadiansToDegrees(FMath::Atan2(Start.Y, Start.X)), 0.0);
		return {FTransform(TowardsStart, FVector(0.0, 0.0, Start.Z)), Radius, Radius};
	}

	// Stars at one speed turn together round one axis, so their distance never changes.
	double StarPairDistanceCm(const UStellarSystemDefinition& Definition, const FStarDefinition& A, const FStarDefinition& B)
	{
		if (FMath::IsNearlyEqual(EffectiveSpeedDegS(Definition, A.Motion.OrbitalSpeedDegS), EffectiveSpeedDegS(Definition, B.Motion.OrbitalSpeedDegS)))
		{
			return FVector::Dist(A.InitialTransform.GetLocation(), B.InitialTransform.GetLocation());
		}
		return StellarOrbitDistance::MinimumDistance(StarPathOf(Definition, A), StarPathOf(Definition, B)).MinDistanceCm;
	}

	TArray<FStellarValidationIssue> CheckBuiltEntries(const UStellarSystemDefinition& Definition, const FStellarBuildPlan& Plan);
	TArray<FStellarPotentialCollision> FindPotentialCollisions(const UStellarSystemDefinition& Definition, const FStellarBuildPlan& Plan);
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
		if (Orbit.Shape == EStellarOrbitShape::Ellipse && Orbit.SemiMinorAxis > Orbit.SemiMajorAxis)
		{
			AddError(Plan, TEXT("Orbit"), Orbit.OrbitId,
				TEXT("SemiMinorAxis must not exceed SemiMajorAxis; turn PlaneOrientation 90 degrees in yaw to lay the long axis along Y."));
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
		if (!Planet.VisualId.IsNone() && !APlanet::ClassHasVisual(Planet.PlanetClass.LoadSynchronous(), Planet.VisualId))
		{
			AddError(Plan, TEXT("Planet"), Planet.PlanetId, TEXT("VisualId is not in the VisualDefinition of PlanetClass."));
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

FStellarValidationResult StellarValidation::Validate(const UStellarSystemDefinition& Definition)
{
	const FStellarBuildPlan Plan = BuildPlan(Definition);
	return {StellarValidationPrivate::CheckBuiltEntries(Definition, Plan), StellarValidationPrivate::FindPotentialCollisions(Definition, Plan)};
}

TArray<FStellarValidationIssue> StellarValidationPrivate::CheckBuiltEntries(const UStellarSystemDefinition& Definition, const FStellarBuildPlan& Plan)
{
	TArray<FStellarValidationIssue> Issues = Plan.Issues;
	if (Definition.TimeScale < 0.f)
	{
		AddIssue(Issues, EStellarIssueSeverity::Error, TEXT("System"), Definition.GetFName(), TEXT("TimeScale must be >= 0; bodies stay still."));
	}
	if (Definition.Stars.IsEmpty())
	{
		AddIssue(Issues, EStellarIssueSeverity::Warning, TEXT("System"), Definition.GetFName(), TEXT("The system has no star."));
	}
	for (int32 Index : Plan.ValidStarIndices)
	{
		const FStarMotion& Motion = Definition.Stars[Index].Motion;
		if (Motion.SwayAmplitudeDeg > 0.f && Motion.SwayPeriodS <= 0.f)
		{
			AddIssue(Issues, EStellarIssueSeverity::Error, TEXT("Star"), Definition.Stars[Index].StarId,
				TEXT("SwayPeriodS must be > 0 while SwayAmplitudeDeg > 0; the star does not sway."));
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

TArray<FStellarPotentialCollision> StellarValidationPrivate::FindPotentialCollisions(const UStellarSystemDefinition& Definition, const FStellarBuildPlan& Plan)
{
	struct FCheckedBody
	{
		FName Id;
		FName OrbitId;
		float CollisionRadiusCm;
		/** Stars first, then planets, each in definition order; a reported pair starts with the earlier body. */
		int32 Order;
	};
	struct FCheckedStar
	{
		const FStarDefinition* Star;
		FCheckedBody Body;
	};
	struct FCheckedPlanet
	{
		const FPlanetDefinition* Planet;
		FCheckedBody Body;
	};

	int32 NextOrder = 0;
	TArray<FCheckedStar> Stars;
	for (int32 Index : Plan.ValidStarIndices)
	{
		const FStarDefinition& Star = Definition.Stars[Index];
		const TOptional<float> BaseRadius = BaseRadiusOf(Star);
		if (!BaseRadius.IsSet() || BaseRadius.GetValue() <= 0.f) continue;
		Stars.Add({&Star, {Star.StarId, NAME_None, BaseRadius.GetValue() * Star.Scale, NextOrder++}});
	}
	TMap<FName, TArray<FCheckedPlanet>> PlanetsByOrbit;
	for (int32 Index : Plan.ValidPlanetIndices)
	{
		const FPlanetDefinition& Planet = Definition.Planets[Index];
		const TOptional<float> BaseRadius = BaseRadiusOf(Planet);
		if (!BaseRadius.IsSet() || BaseRadius.GetValue() <= 0.f) continue;
		const float CollisionRadiusCm = BaseRadius.GetValue() * Planet.Scale * Planet.CollisionScale;
		PlanetsByOrbit.FindOrAdd(Planet.OrbitId).Add({&Planet, {Planet.PlanetId, Planet.OrbitId, CollisionRadiusCm, NextOrder++}});
	}

	TArray<FStellarPotentialCollision> Collisions;
	const auto ReportIfWithinThreshold = [&Definition, &Collisions](FCheckedBody A, FCheckedBody B, double DistanceCm)
	{
		const float Threshold = A.CollisionRadiusCm + B.CollisionRadiusCm + Definition.SafetyMarginCm;
		if (DistanceCm > Threshold) return;
		if (B.Order < A.Order) Swap(A, B);
		FStellarPotentialCollision& Collision = Collisions.AddDefaulted_GetRef();
		Collision.BodyA = A.Id;
		Collision.BodyB = B.Id;
		Collision.OrbitIdA = A.OrbitId;
		Collision.OrbitIdB = B.OrbitId;
		Collision.MinimumDistanceCm = static_cast<float>(DistanceCm);
		Collision.CollisionThresholdCm = Threshold;
	};

	for (int32 S = 0; S < Stars.Num(); ++S)
	{
		for (int32 T = S + 1; T < Stars.Num(); ++T)
		{
			ReportIfWithinThreshold(Stars[S].Body, Stars[T].Body, StarPairDistanceCm(Definition, *Stars[S].Star, *Stars[T].Star));
		}
		const FOrbitCurve StarPath = StarPathOf(Definition, *Stars[S].Star);
		for (int32 OrbitIndex : Plan.ValidOrbitIndices)
		{
			const FOrbitDefinition& Orbit = Definition.Orbits[OrbitIndex];
			const TArray<FCheckedPlanet>* Planets = PlanetsByOrbit.Find(Orbit.OrbitId);
			if (!Planets) continue;
			const double DistanceCm = StellarOrbitDistance::MinimumDistance(StarPath, CurveOf(Orbit)).MinDistanceCm;
			for (const FCheckedPlanet& Planet : *Planets)
			{
				ReportIfWithinThreshold(Stars[S].Body, Planet.Body, DistanceCm);
			}
		}
	}

	for (int32 I = 0; I < Plan.ValidOrbitIndices.Num(); ++I)
	{
		const FOrbitDefinition& OrbitA = Definition.Orbits[Plan.ValidOrbitIndices[I]];
		const TArray<FCheckedPlanet>* PlanetsA = PlanetsByOrbit.Find(OrbitA.OrbitId);
		if (!PlanetsA) continue;
		for (int32 P = 0; P < PlanetsA->Num(); ++P)
		{
			for (int32 Q = P + 1; Q < PlanetsA->Num(); ++Q)
			{
				const FCheckedPlanet& A = (*PlanetsA)[P];
				const FCheckedPlanet& B = (*PlanetsA)[Q];
				ReportIfWithinThreshold(A.Body, B.Body, SharedOrbitDistanceCm(Definition, OrbitA, *A.Planet, *B.Planet));
			}
		}
		for (int32 J = I + 1; J < Plan.ValidOrbitIndices.Num(); ++J)
		{
			const FOrbitDefinition& OrbitB = Definition.Orbits[Plan.ValidOrbitIndices[J]];
			const TArray<FCheckedPlanet>* PlanetsB = PlanetsByOrbit.Find(OrbitB.OrbitId);
			if (!PlanetsB) continue;
			const double DistanceCm = StellarOrbitDistance::MinimumDistance(CurveOf(OrbitA), CurveOf(OrbitB)).MinDistanceCm;
			for (const FCheckedPlanet& A : *PlanetsA)
			{
				for (const FCheckedPlanet& B : *PlanetsB)
				{
					ReportIfWithinThreshold(A.Body, B.Body, DistanceCm);
				}
			}
		}
	}
	Collisions.Sort([](const FStellarPotentialCollision& L, const FStellarPotentialCollision& R)
	{
		if (L.MinimumDistanceCm != R.MinimumDistanceCm) return L.MinimumDistanceCm < R.MinimumDistanceCm;
		return L.BodyA != R.BodyA ? L.BodyA.LexicalLess(R.BodyA) : L.BodyB.LexicalLess(R.BodyB);
	});
	return Collisions;
}
