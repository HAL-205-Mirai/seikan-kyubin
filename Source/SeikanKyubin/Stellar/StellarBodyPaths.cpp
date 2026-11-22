#include "Stellar/StellarBodyPaths.h"

#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"

namespace StellarBodyPathsPrivate
{
	constexpr int32 SweptOrbitSamples = 64;
}

TArray<FVector> StellarBodyPaths::SampleBodyPath(const AActor& Body)
{
	using StellarBodyPathsPrivate::SweptOrbitSamples;

	TArray<FVector> Path;
	const APlanet* Planet = Cast<APlanet>(&Body);
	const AStar* Star = Cast<AStar>(&Body);
	const bool bPlanetMoves = Planet && Planet->Orbit && Planet->OrbitalSpeedDegS * Planet->TimeScale != 0.f;
	const bool bStarMoves = Star && Star->HasOrbitalMotion();
	if (!bPlanetMoves && !bStarMoves)
	{
		Path.Add(Body.GetActorLocation());
		return Path;
	}
	for (int32 Sample = 0; Sample < SweptOrbitSamples; ++Sample)
	{
		const float PhaseDeg = 360.f * Sample / SweptOrbitSamples;
		Path.Add(bPlanetMoves ? Planet->Orbit->GetOrbitPosition(PhaseDeg) : Star->GetOrbitPosition(PhaseDeg));
	}
	return Path;
}

TArray<TInterval<double>> StellarBodyPaths::GatherSweptRadii(const UWorld& World, const AActor* CentreActor,
	const TArray<FVector>& CentrePath, const double ClearanceCm, const bool bIncludeStillBodies)
{
	const bool bCentreMoves = CentrePath.Num() > 1;
	TArray<TInterval<double>> SweptRadii;
	const auto AddSweptBody = [&](const AActor& Body, const float BodyRadiusCm)
	{
		const TArray<FVector> BodyPath = SampleBodyPath(Body);
		const bool bBodyMoves = BodyPath.Num() > 1;
		// A still body round a still centre is left to the obstacles, unless the caller turns round the centre.
		if (&Body == CentreActor || (!bBodyMoves && !bCentreMoves && !bIncludeStillBodies))
		{
			return;
		}
		// Every pair of phases, since the body and the centre need not move in step.
		TInterval<double> Swept;
		for (const FVector& BodyPoint : BodyPath)
		{
			for (const FVector& CentrePoint : CentrePath)
			{
				Swept.Include(FVector::Dist(CentrePoint, BodyPoint));
			}
		}
		Swept.Expand(BodyRadiusCm + ClearanceCm);
		SweptRadii.Add(Swept);
	};
	for (const APlanet* Planet : TActorRange<APlanet>(&World))
	{
		AddSweptBody(*Planet, Planet->GetBodyRadiusCm());
	}
	for (const AStar* Star : TActorRange<AStar>(&World))
	{
		AddSweptBody(*Star, Star->GetBodyRadiusCm());
	}
	return SweptRadii;
}
