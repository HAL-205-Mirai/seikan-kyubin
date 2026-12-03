#include "Cargo/CargoField.h"

#include "Cargo/CargoDefinition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoField, Log, All);

namespace CargoFieldPrivate
{
	TAutoConsoleVariable<int32> CVarShowOrbits(
		TEXT("skkb.CargoField.ShowOrbits"), 0,
		TEXT("1: draws the orbit of every floating cargo of every cargo field each frame."));

	const FLinearColor OrbitColour(0.4f, 1.f, 0.4f);
	constexpr int32 OrbitSides = 64;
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
}

ACargoField::ACargoField()
{
	PrimaryActorTick.bCanEverTick = true;
	CargoClass = ACargoActor::StaticClass();
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Preview = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Preview"));
	Preview->SetupAttachment(GetRootComponent());
	Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Preview->SetGenerateOverlapEvents(false);
	Preview->SetCanEverAffectNavigation(false);
	Preview->SetHiddenInGame(true);
	Preview->bIsEditorOnly = true;

	EditorLines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("EditorLines"));
	EditorLines->SetupAttachment(GetRootComponent());
	EditorLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorLines->SetGenerateOverlapEvents(false);
	EditorLines->SetCastShadow(false);
	EditorLines->SetHiddenInGame(true);
	EditorLines->PrimaryComponentTick.bCanEverTick = false;
	EditorLines->bIsEditorOnly = true;
}

void ACargoField::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshPreview();
}

void ACargoField::BeginPlay()
{
	Super::BeginPlay();

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FResolvedSource& Resolved : ResolveSources())
	{
		const UCargoSource& Source = *Resolved.Source;
		for (const FFieldCargo& Generated : Source.Generate(Resolved.Context))
		{
			ACargoActor* NewCargo =
				GetWorld()->SpawnActor<ACargoActor>(CargoClass, FTransform(Generated.Orbit.GetPoint()), Params);
			NewCargo->SetDefinition(Source.Cargo, Source.CargoScale * Generated.Scale);
			NewCargo->GetMesh()->SetCachedMaxDrawDistance(MaxDrawDistanceCm);
			NewCargo->GetGlowShell()->SetCachedMaxDrawDistance(MaxDrawDistanceCm);
			NewCargo->StartFloating(Generated.Orbit, Generated.Spin);
			Cargo.Add(NewCargo);
		}
	}
}

void ACargoField::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CargoFieldPrivate::CVarShowOrbits.GetValueOnGameThread() != 0)
	{
		DrawLiveOrbits();
	}
}

void ACargoField::RefreshPreview()
{
	// Editor-only components are stripped from cooked builds.
	if (!Preview || !EditorLines)
	{
		return;
	}
	const TArray<FResolvedSource> Resolved = ResolveSources();
	TArray<FFieldCargo> Generated;
	if (bDrawPreview || bDrawOrbits)
	{
		for (const FResolvedSource& One : Resolved)
		{
			Generated.Append(One.Source->Generate(One.Context));
		}
	}
	DrawPreviewCargo(Resolved.IsEmpty() ? nullptr : Resolved[0].Source, Generated);
	DrawEditorLines(Resolved, Generated);
}

void ACargoField::DrawPreviewCargo(const UCargoSource* LookSource, const TArray<FFieldCargo>& Generated)
{
	Preview->ClearInstances();
	Preview->SetVisibility(bDrawPreview);
	if (!bDrawPreview)
	{
		return;
	}

	// One instanced mesh shows one look, so every item's start points use the first item's.
	const UCargoDefinition* Look = LookSource && LookSource->Cargo ? LookSource->Cargo.Get() : GetDefault<UCargoDefinition>();
	Look->ApplyTo(*Preview, LookSource ? LookSource->CargoScale : 1.f);
	Preview->SetCullDistances(0, FMath::RoundToInt(MaxDrawDistanceCm));
	const FVector BaseScale = Preview->GetRelativeScale3D();
	for (const FFieldCargo& One : Generated)
	{
		Preview->AddInstance(
			FTransform(One.Spin.GetRotation(), One.Orbit.GetPoint(), BaseScale * One.Scale), true);
	}
}

void ACargoField::DrawEditorLines(const TArray<FResolvedSource>& Resolved, const TArray<FFieldCargo>& Generated)
{
	using namespace CargoFieldPrivate;

	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	EditorLines->Flush();
	if (bDrawRange)
	{
		for (const FResolvedSource& One : Resolved)
		{
			One.Source->DrawRange(*EditorLines, One.Context);
		}
	}
	if (bDrawOrbits)
	{
		for (const FFieldCargo& One : Generated)
		{
			const FCargoOrbit& Orbit = One.Orbit;
			EditorLines->DrawCircle(Orbit.GetCentre(), Orbit.StartAxis, Orbit.TangentAxis, OrbitColour,
				static_cast<float>(Orbit.RadiusCm), OrbitSides, SDPG_World);
		}
	}
	// DrawLine does not recompute bounds, so without this the proxy is culled once the actor is out of view.
	EditorLines->UpdateBounds();
}

void ACargoField::DrawLiveOrbits() const
{
	for (const ACargoActor* Floating : Cargo)
	{
		if (!IsValid(Floating) || Floating->GetState() != ECargoState::Floating)
		{
			continue;
		}
		const FCargoOrbit& Orbit = Floating->GetOrbit();
		DrawDebugCircle(GetWorld(), Orbit.GetCentre(), Orbit.RadiusCm, CargoFieldPrivate::OrbitSides,
			CargoFieldPrivate::OrbitColour.ToFColor(true), false, -1.f, SDPG_World, 0.f, Orbit.StartAxis,
			Orbit.TangentAxis, false);
	}
}

ACargoField* ACargoField::FindNearest(const UWorld* World, const FVector& Point)
{
	ACargoField* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (TActorIterator<ACargoField> It(World); It; ++It)
	{
		const double DistanceCm = FVector::Dist(Point, It->FindNearestSource(Point).Context.CentreCm);
		if (DistanceCm < NearestCm)
		{
			Nearest = *It;
			NearestCm = DistanceCm;
		}
	}
	return Nearest;
}

void ACargoField::AdoptCargo(ACargoActor& NewCargo, const FVector& Velocity)
{
	using namespace CargoFieldPrivate;

	FRandomStream Stream(FMath::Rand());
	const FResolvedSource Nearest = FindNearestSource(NewCargo.GetActorLocation());
	const FVector Offset = NewCargo.GetActorLocation() - Nearest.Context.CentreCm;

	FCargoOrbit Orbit;
	Orbit.CentreActor = Nearest.Context.CentreActor;
	Orbit.CentreCm = Nearest.Context.CentreCm;
	Orbit.StartAxis = Offset.GetSafeNormal();
	Orbit.RadiusCm = Offset.Size();
	const FVector AroundCentre = FVector::VectorPlaneProject(Velocity, Orbit.StartAxis);
	double Turn = 1.0;
	if (AroundCentre.IsNearlyZero())
	{
		const FQuat Tilt(Orbit.StartAxis, Stream.FRandRange(0.0, UE_TWO_PI));
		Orbit.TangentAxis = Tilt.RotateVector(UCargoSource::GetAnyPerpendicular(Orbit.StartAxis));
		Turn = Stream.FRand() < 0.5f ? -1.0 : 1.0;
	}
	else
	{
		Orbit.TangentAxis = AroundCentre.GetSafeNormal();
	}
	const double TargetSpeedCmS = Stream.FRandRange(AdoptSpeedRangeCmS.Min, AdoptSpeedRangeCmS.Max);
	const bool bHasRadius = Orbit.RadiusCm > UE_KINDA_SMALL_NUMBER;
	Orbit.AngularSpeedRadS = bHasRadius ? Turn * AroundCentre.Size() / Orbit.RadiusCm : 0.0;
	const double TargetAngularSpeedRadS = bHasRadius ? Turn * TargetSpeedCmS / Orbit.RadiusCm : 0.0;

	const UCargoSource& Look = Nearest.Source ? *Nearest.Source : *GetDefault<UCargoSource>();
	FCargoSpin Spin = Look.RollSpin(Stream);
	Spin.StartRotation = NewCargo.GetMesh()->GetRelativeRotation().Quaternion();

	NewCargo.StartFloating(Orbit, Spin, TargetAngularSpeedRadS);
	Cargo.AddUnique(&NewCargo);
}

AStellarSystemActor* ACargoField::FindSystemActor(const UCargoSource& Source) const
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

TArray<ACargoField::FResolvedSource> ACargoField::ResolveSources() const
{
	TArray<FResolvedSource> Resolved;
	if (!Sources)
	{
		return Resolved;
	}
	const TArray<FSphere> Obstacles = GatherObstacles();
	for (int32 Index = 0; Index < Sources->Sources.Num(); ++Index)
	{
		const UCargoSource* Source = Sources->Sources[Index];
		const AStellarSystemActor* System = Source ? FindSystemActor(*Source) : nullptr;
		if (!System)
		{
			if (GetWorld()->IsGameWorld())
			{
				UE_LOG(LogCargoField, Warning, TEXT("%s: no system actor for Sources[%d]; left out."), *GetName(), Index);
			}
			continue;
		}
		FResolvedSource& One = Resolved.AddDefaulted_GetRef();
		One.Source = Source;
		One.Context.CentreCm = System->GetActorLocation();
		One.Context.CentreActor = const_cast<AStellarSystemActor*>(System);
		One.Context.Obstacles = Obstacles;
		One.Context.SweptRadii = GatherSweptRadii(*System);
		One.Context.Seed = Seed + Index;
	}
	return Resolved;
}

ACargoField::FResolvedSource ACargoField::FindNearestSource(const FVector& Point) const
{
	FResolvedSource Nearest;
	Nearest.Context.CentreCm = GetActorLocation();
	if (!Sources)
	{
		return Nearest;
	}
	double NearestCm = TNumericLimits<double>::Max();
	for (const UCargoSource* Source : Sources->Sources)
	{
		const AStellarSystemActor* System = Source ? FindSystemActor(*Source) : nullptr;
		const double DistanceCm = System ? FVector::Dist(Point, System->GetActorLocation()) : NearestCm;
		if (System && DistanceCm < NearestCm)
		{
			Nearest.Source = Source;
			Nearest.Context.CentreCm = System->GetActorLocation();
			Nearest.Context.CentreActor = const_cast<AStellarSystemActor*>(System);
			NearestCm = DistanceCm;
		}
	}
	return Nearest;
}

TArray<FSphere> ACargoField::GatherObstacles() const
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

TArray<TInterval<double>> ACargoField::GatherSweptRadii(const AActor& CentreActor) const
{
	using namespace CargoFieldPrivate;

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
