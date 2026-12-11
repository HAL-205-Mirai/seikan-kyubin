#include "Cargo/CargoSourceSpawner.h"

#include "CoreGlobals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogCargoSourceSpawner, Log, All);

namespace CargoSourceSpawnerPrivate
{
	constexpr int32 SweptOrbitSamples = 64;

	/** Points a body passes through: samples of its whole orbit while it moves, else only where it is. */
	TArray<FVector> SampleBodyPath(const AActor& Body)
	{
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

	// Same reason as AStellarSystemActor's bodies: Destroy leaves the editor selection's element handles alive and the next GC asserts.
	void DeselectInEditor(AActor& SourceActor)
	{
#if WITH_EDITOR
		if (!GEditor || SourceActor.GetWorld()->WorldType != EWorldType::Editor) return;
		for (UActorComponent* Component : SourceActor.GetComponents())
		{
			if (Component && Component->IsSelected())
			{
				GEditor->SelectComponent(Component, false, true);
			}
		}
		if (SourceActor.IsSelected())
		{
			GEditor->SelectActor(&SourceActor, false, true);
		}
#endif
	}

#if WITH_EDITOR
	FString MakeLabel(const UCargoSource& Source, const TSubclassOf<ACargoSourceActor>& ActorClass)
	{
		FString Label = ActorClass->GetName();
		Label.RemoveFromEnd(TEXT("Actor"));
		Label += TEXT("_") + Source.System->GetName();
		if (const UBodyCargoSource* BodySource = Cast<UBodyCargoSource>(&Source))
		{
			Label += TEXT("_") + BodySource->BodyId.ToString();
		}
		return Label;
	}
#endif
}

ACargoSourceSpawner::ACargoSourceSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ACargoSourceSpawner::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (GetWorld()->WorldType == EWorldType::Editor)
	{
		RebuildSourceActors();
	}
}

void ACargoSourceSpawner::BeginPlay()
{
	Super::BeginPlay();

	RebuildSourceActors();
	// In a world that has begun play, FinishSpawning already began each source actor's play.
	for (ACargoSourceActor* SourceActor : SourceActors)
	{
		if (!SourceActor->HasActorBegunPlay())
		{
			SourceActor->DispatchBeginPlay();
		}
	}
}

void ACargoSourceSpawner::UnregisterAllComponents(const bool bForReregister)
{
	DestroySourceActors();
	Super::UnregisterAllComponents(bForReregister);
}

void ACargoSourceSpawner::RefreshPreview()
{
	// A source actor that is made after play began would begin play and spawn its cargo again.
	if (!GetWorld()->HasBegunPlay())
	{
		RebuildSourceActors();
	}
}

void ACargoSourceSpawner::DestroySourceActors()
{
#if WITH_EDITOR
	// Destroy records the level in GUndo even for transient actors.
	TGuardValue<ITransaction*> SuppressTransaction(GUndo, nullptr);
#endif
	const TArray<TObjectPtr<ACargoSourceActor>> Old = MoveTemp(SourceActors);
	SourceActors.Reset();
	for (ACargoSourceActor* SourceActor : Old)
	{
		if (IsValid(SourceActor) && !SourceActor->IsActorBeingDestroyed())
		{
			CargoSourceSpawnerPrivate::DeselectInEditor(*SourceActor);
			SourceActor->Destroy(false, false);
		}
	}
}

void ACargoSourceSpawner::RebuildSourceActors()
{
#if WITH_EDITOR
	TGuardValue<ITransaction*> SuppressTransaction(GUndo, nullptr);
#endif
	DestroySourceActors();
	UWorld* World = GetWorld();
	if (!Sources || !World || World->bIsTearingDown)
	{
		return;
	}
	const TArray<FSphere> Obstacles = GatherObstacles();
	for (int32 Index = 0; Index < Sources->Sources.Num(); ++Index)
	{
		const UCargoSource* Source = Sources->Sources[Index];
		AStellarSystemActor* System = Source ? FindSystemActor(*Source) : nullptr;
		AActor* Centre = System ? Source->FindCentreActor(*System) : nullptr;
		if (!Centre)
		{
			if (World->IsGameWorld())
			{
				UE_LOG(LogCargoSourceSpawner, Warning, TEXT("%s: no system actor or body for Sources[%d]; left out."), *GetName(), Index);
			}
			continue;
		}
		FCargoSourceActorSetup Setup;
		Setup.Item = Source;
		Setup.Context.CentreCm = Centre->GetActorLocation();
		Setup.Context.CentreActor = Centre;
		Setup.Context.SystemActor = System;
		Setup.Context.Obstacles = Obstacles;
		Setup.Context.SweptRadii = GatherSweptRadii(*Centre);
		Setup.Context.Seed = Seed + Index;
		Setup.MaxDrawDistanceCm = MaxDrawDistanceCm;
		Setup.bDrawPreview = bDrawPreview;
		Setup.bDrawRange = bDrawRange;
		Setup.bDrawOrbits = bDrawOrbits;
		SpawnSourceActor(Setup, *Centre);
	}
}

void ACargoSourceSpawner::SpawnSourceActor(const FCargoSourceActorSetup& Setup, AActor& CentreActor)
{
	const TSubclassOf<ACargoSourceActor> ActorClass = Setup.Item->GetActorClass();
	if (!ActorClass)
	{
		return;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.OverrideLevel = GetLevel();
	SpawnParams.ObjectFlags = RF_Transient | RF_DuplicateTransient | RF_TextExportTransient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.bDeferConstruction = true;

	const FTransform Transform(CentreActor.GetActorLocation());
	ACargoSourceActor* SourceActor = GetWorld()->SpawnActor<ACargoSourceActor>(ActorClass, Transform, SpawnParams);
	if (!SourceActor)
	{
		return;
	}
	SourceActor->Configure(Setup);
	SourceActor->ClearFlags(RF_Transactional);
	SourceActors.Add(SourceActor);
	SourceActor->FinishSpawning(Transform);
	SourceActor->AttachToActor(&CentreActor, FAttachmentTransformRules::KeepWorldTransform);
#if WITH_EDITOR
	if (GetWorld()->WorldType == EWorldType::Editor)
	{
		SourceActor->SetActorLabel(CargoSourceSpawnerPrivate::MakeLabel(*Setup.Item, ActorClass), false);
		SourceActor->SetLockLocation(true);
	}
#endif
}

AStellarSystemActor* ACargoSourceSpawner::FindSystemActor(const UCargoSource& Source) const
{
	for (AStellarSystemActor* System : TActorRange<AStellarSystemActor>(GetWorld()))
	{
		if (Source.System && System->Definition == Source.System)
		{
			return System;
		}
	}
	return nullptr;
}

TArray<FSphere> ACargoSourceSpawner::GatherObstacles() const
{
	TArray<FSphere> Obstacles;
	// The body radius, not the actor bounds: rings, atmospheres and orbit lines have no collision.
	const auto AddBody = [&Obstacles](const auto& Body)
	{
		Obstacles.Emplace(Body.GetActorLocation(), Body.GetBodyRadiusCm());
	};
	for (const APlanet* Planet : TActorRange<APlanet>(GetWorld()))
	{
		AddBody(*Planet);
	}
	for (const AStar* Star : TActorRange<AStar>(GetWorld()))
	{
		AddBody(*Star);
	}
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Obstacles.Emplace(It->GetActorLocation(), 0.0);
	}
	return Obstacles;
}

TArray<TInterval<double>> ACargoSourceSpawner::GatherSweptRadii(const AActor& CentreActor) const
{
	using namespace CargoSourceSpawnerPrivate;

	const TArray<FVector> CentrePath = SampleBodyPath(CentreActor);
	const bool bCentreMoves = CentrePath.Num() > 1;
	TArray<TInterval<double>> SweptRadii;
	const auto AddSweptBody = [&](const AActor& Body, const float BodyRadiusCm)
	{
		const TArray<FVector> BodyPath = SampleBodyPath(Body);
		const bool bBodyMoves = BodyPath.Num() > 1;
		// A still body round a still centre is left to the obstacles.
		if (&Body == &CentreActor || (!bBodyMoves && !bCentreMoves))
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
		Swept.Expand(BodyRadiusCm);
		SweptRadii.Add(Swept);
	};
	for (const APlanet* Planet : TActorRange<APlanet>(GetWorld()))
	{
		AddSweptBody(*Planet, Planet->GetBodyRadiusCm());
	}
	for (const AStar* Star : TActorRange<AStar>(GetWorld()))
	{
		AddSweptBody(*Star, Star->GetBodyRadiusCm());
	}
	return SweptRadii;
}
