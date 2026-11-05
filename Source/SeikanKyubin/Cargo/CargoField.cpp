#include "Cargo/CargoField.h"

#include "Cargo/CargoDefinition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Math/RandomStream.h"
#include "World/PlanetActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoField, Log, All);

namespace CargoFieldPrivate
{
	FVector GetAnyPerpendicular(const FVector& Axis)
	{
		const FVector Helper = FMath::Abs(Axis.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
		return FVector::CrossProduct(Axis, Helper).GetSafeNormal();
	}

	/** Uniform in the shell's volume, not its radius, so the cargo do not crowd its inner side. */
	double GetShellRadius(FRandomStream& Stream, const double MinCm, const double MaxCm)
	{
		const double MinCubed = MinCm * MinCm * MinCm;
		const double MaxCubed = MaxCm * MaxCm * MaxCm;
		return FMath::Pow(FMath::Lerp(MinCubed, MaxCubed, double(Stream.FRand())), 1.0 / 3.0);
	}
}

ACargoField::ACargoField()
{
	CargoClass = ACargoActor::StaticClass();
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Preview = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Preview"));
	Preview->SetupAttachment(GetRootComponent());
	Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Preview->SetGenerateOverlapEvents(false);
	Preview->SetCanEverAffectNavigation(false);
	Preview->SetHiddenInGame(true);
	Preview->bIsEditorOnly = true;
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
	for (const FCargoOrbit& Orbit : GenerateOrbits(GatherObstacles()))
	{
		ACargoActor* NewCargo = GetWorld()->SpawnActor<ACargoActor>(CargoClass, FTransform(Orbit.GetPoint()), Params);
		NewCargo->SetDefinition(Definition, CargoScale);
		NewCargo->StartFloating(Orbit);
		Cargo.Add(NewCargo);
	}
}

void ACargoField::RefreshPreview()
{
	// An editor-only component is stripped from cooked builds.
	if (!Preview)
	{
		return;
	}
	Preview->ClearInstances();
	Preview->SetVisibility(bDrawPreview);
	if (!bDrawPreview)
	{
		return;
	}

	const UCargoDefinition* Look = Definition ? Definition.Get() : GetDefault<UCargoDefinition>();
	Look->ApplyTo(*Preview, CargoScale);
	const FVector InstanceScale = Preview->GetRelativeScale3D();
	for (const FCargoOrbit& Orbit : GenerateOrbits(GatherObstacles()))
	{
		Preview->AddInstance(FTransform(FQuat::Identity, Orbit.GetPoint(), InstanceScale), true);
	}
}

FVector ACargoField::GetCentre() const
{
	return OrbitCentre ? OrbitCentre->GetActorLocation() : GetActorLocation();
}

TArray<FSphere> ACargoField::GatherObstacles() const
{
	TArray<FSphere> Obstacles;
	for (TActorIterator<APlanetActor> It(GetWorld()); It; ++It)
	{
		FVector Origin;
		FVector Extent;
		It->GetActorBounds(false, Origin, Extent);
		Obstacles.Emplace(Origin, Extent.GetMax());
	}
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Obstacles.Emplace(It->GetActorLocation(), 0.0);
	}
	return Obstacles;
}

bool ACargoField::IsClear(const FVector& Point, const TArray<FSphere>& Obstacles) const
{
	return !Obstacles.ContainsByPredicate([&](const FSphere& Obstacle)
	{
		return FVector::Dist(Point, Obstacle.Center) < Obstacle.W + ClearanceCm;
	});
}

TArray<FCargoOrbit> ACargoField::GenerateOrbits(const TArray<FSphere>& Obstacles) const
{
	using namespace CargoFieldPrivate;

	const FVector Centre = GetCentre();
	TArray<FCargoOrbit> Orbits;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FRandomStream Stream(static_cast<int32>(HashCombine(GetTypeHash(Seed), GetTypeHash(Index))));
		FVector Offset;
		int32 Tries = 0;
		do
		{
			Offset = Stream.VRand() * GetShellRadius(Stream, MinRadiusCm, MaxRadiusCm);
			++Tries;
		}
		while (!IsClear(Centre + Offset, Obstacles) && Tries < MaxPlacementTries);
		if (!IsClear(Centre + Offset, Obstacles))
		{
			UE_LOG(LogCargoField, Warning, TEXT("%s: no free start point for cargo %d; left out."), *GetName(), Index);
			continue;
		}

		FCargoOrbit Orbit;
		Orbit.CentreActor = OrbitCentre;
		Orbit.CentreCm = Centre;
		Orbit.StartAxis = Offset.GetSafeNormal();
		const FQuat Tilt(Orbit.StartAxis, Stream.FRandRange(0.0, UE_TWO_PI));
		Orbit.TangentAxis = Tilt.RotateVector(GetAnyPerpendicular(Orbit.StartAxis));
		Orbit.RadiusCm = Offset.Size();
		const double Speed = Stream.FRandRange(MinSpeedCmS, MaxSpeedCmS);
		const double Turn = Stream.FRand() < 0.5f ? -1.0 : 1.0;
		Orbit.AngularSpeedRadS = Orbit.RadiusCm > UE_KINDA_SMALL_NUMBER ? Turn * Speed / Orbit.RadiusCm : 0.0;
		Orbits.Add(Orbit);
	}
	return Orbits;
}
