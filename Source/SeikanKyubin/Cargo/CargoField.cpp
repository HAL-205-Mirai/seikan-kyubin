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

DEFINE_LOG_CATEGORY_STATIC(LogCargoField, Log, All);

namespace CargoFieldPrivate
{
	TAutoConsoleVariable<int32> CVarShowOrbits(
		TEXT("skkb.CargoField.ShowOrbits"), 0,
		TEXT("1: draws the orbit of every floating cargo of every cargo field each frame."));

	const FLinearColor RangeColour(0.2f, 0.8f, 1.f);
	const FLinearColor OrbitColour(0.4f, 1.f, 0.4f);
	constexpr int32 RangeSegments = 24;
	constexpr int32 OrbitSides = 64;
	constexpr int32 SweptOrbitSamples = 64;

	FVector GetAnyPerpendicular(const FVector& Axis)
	{
		const FVector Helper = FMath::Abs(Axis.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
		return FVector::CrossProduct(Axis, Helper).GetSafeNormal();
	}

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
	for (const FFieldCargo& Generated : GenerateCargo(GatherObstacles(), GatherSweptRadii()))
	{
		ACargoActor* NewCargo =
			GetWorld()->SpawnActor<ACargoActor>(CargoClass, FTransform(Generated.Orbit.GetPoint()), Params);
		NewCargo->SetDefinition(Definition, CargoScale * Generated.Scale);
		NewCargo->GetMesh()->SetCachedMaxDrawDistance(MaxDrawDistanceCm);
		NewCargo->GetGlowShell()->SetCachedMaxDrawDistance(MaxDrawDistanceCm);
		NewCargo->StartFloating(Generated.Orbit, Generated.Spin);
		Cargo.Add(NewCargo);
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

#if WITH_EDITOR
void ACargoField::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// Clamped before Super, which reruns construction and so draws with the clamped values.
	const FName Changed = PropertyChangedEvent.GetMemberPropertyName();
	if (Changed == GET_MEMBER_NAME_CHECKED(ACargoField, MinRadiusCm))
	{
		MinRadiusCm = FMath::Min(MinRadiusCm, MaxRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(ACargoField, MaxRadiusCm))
	{
		MaxRadiusCm = FMath::Max(MaxRadiusCm, MinRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(ACargoField, MinSpeedCmS))
	{
		MinSpeedCmS = FMath::Min(MinSpeedCmS, MaxSpeedCmS);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(ACargoField, MaxSpeedCmS))
	{
		MaxSpeedCmS = FMath::Max(MaxSpeedCmS, MinSpeedCmS);
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

void ACargoField::RefreshPreview()
{
	// Editor-only components are stripped from cooked builds.
	if (!Preview || !EditorLines)
	{
		return;
	}
	const bool bNeedCargo = bDrawPreview || bDrawOrbits;
	const TArray<FFieldCargo> Generated =
		bNeedCargo ? GenerateCargo(GatherObstacles(), GatherSweptRadii()) : TArray<FFieldCargo>();
	DrawPreviewCargo(Generated);
	DrawEditorLines(Generated);
}

void ACargoField::DrawPreviewCargo(const TArray<FFieldCargo>& Generated)
{
	Preview->ClearInstances();
	Preview->SetVisibility(bDrawPreview);
	if (!bDrawPreview)
	{
		return;
	}

	const UCargoDefinition* Look = Definition ? Definition.Get() : GetDefault<UCargoDefinition>();
	Look->ApplyTo(*Preview, CargoScale);
	Preview->SetCullDistances(0, FMath::RoundToInt(MaxDrawDistanceCm));
	const FVector BaseScale = Preview->GetRelativeScale3D();
	for (const FFieldCargo& One : Generated)
	{
		Preview->AddInstance(
			FTransform(One.Spin.GetRotation(), One.Orbit.GetPoint(), BaseScale * One.Scale), true);
	}
}

void ACargoField::DrawEditorLines(const TArray<FFieldCargo>& Generated)
{
	using namespace CargoFieldPrivate;

	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	EditorLines->Flush();
	if (bDrawRange)
	{
		const FVector Centre = GetCentre();
		EditorLines->DrawSphere(Centre, MinRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
		EditorLines->DrawSphere(Centre, MaxRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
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
		const double DistanceToCentre = FVector::Dist(Point, It->GetCentre());
		const double DistanceToShell = FMath::Abs(DistanceToCentre - FMath::Clamp<double>(DistanceToCentre, It->MinRadiusCm, It->MaxRadiusCm));
		if (DistanceToShell < NearestCm)
		{
			Nearest = *It;
			NearestCm = DistanceToShell;
		}
	}
	return Nearest;
}

void ACargoField::AdoptCargo(ACargoActor& NewCargo, const FVector& Velocity)
{
	using namespace CargoFieldPrivate;

	FRandomStream Stream(FMath::Rand());
	const FVector Offset = NewCargo.GetActorLocation() - GetCentre();

	FCargoOrbit Orbit;
	Orbit.CentreActor = OrbitCentre;
	Orbit.CentreCm = GetCentre();
	Orbit.StartAxis = Offset.GetSafeNormal();
	Orbit.RadiusCm = Offset.Size();
	const FVector AroundCentre = FVector::VectorPlaneProject(Velocity, Orbit.StartAxis);
	double Turn = 1.0;
	if (AroundCentre.IsNearlyZero())
	{
		const FQuat Tilt(Orbit.StartAxis, Stream.FRandRange(0.0, UE_TWO_PI));
		Orbit.TangentAxis = Tilt.RotateVector(GetAnyPerpendicular(Orbit.StartAxis));
		Turn = Stream.FRand() < 0.5f ? -1.0 : 1.0;
	}
	else
	{
		Orbit.TangentAxis = AroundCentre.GetSafeNormal();
	}
	const double TargetSpeedCmS = Stream.FRandRange(MinSpeedCmS, MaxSpeedCmS);
	const bool bHasRadius = Orbit.RadiusCm > UE_KINDA_SMALL_NUMBER;
	Orbit.AngularSpeedRadS = bHasRadius ? Turn * AroundCentre.Size() / Orbit.RadiusCm : 0.0;
	const double TargetAngularSpeedRadS = bHasRadius ? Turn * TargetSpeedCmS / Orbit.RadiusCm : 0.0;

	FCargoSpin Spin = RollSpin(Stream);
	Spin.StartRotation = NewCargo.GetMesh()->GetRelativeRotation().Quaternion();

	NewCargo.StartFloating(Orbit, Spin, TargetAngularSpeedRadS);
	Cargo.AddUnique(&NewCargo);
}

FVector ACargoField::GetCentre() const
{
	return OrbitCentre ? OrbitCentre->GetActorLocation() : GetActorLocation();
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

TArray<TInterval<double>> ACargoField::GatherSweptRadii() const
{
	using namespace CargoFieldPrivate;

	const TArray<FVector> CentrePath = OrbitCentre ? SampleBodyPath(*OrbitCentre) : TArray<FVector>{ GetActorLocation() };
	const bool bCentreMoves = CentrePath.Num() > 1;
	TArray<TInterval<double>> SweptRadii;
	const auto AddSweptBody = [&](const AActor& Body, const float BodyRadiusCm)
	{
		const TArray<FVector> BodyPath = SampleBodyPath(Body);
		const bool bBodyMoves = BodyPath.Num() > 1;
		// A still body round a still centre is left to the obstacles.
		if (&Body == OrbitCentre.Get() || (!bBodyMoves && !bCentreMoves))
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

bool ACargoField::IsClear(const FVector& Point, const TArray<FSphere>& Obstacles) const
{
	return !Obstacles.ContainsByPredicate([&](const FSphere& Obstacle)
	{
		return FVector::Dist(Point, Obstacle.Center) < Obstacle.W + ClearanceCm;
	});
}

FCargoSpin ACargoField::RollSpin(FRandomStream& Stream) const
{
	const auto RollSigned = [&Stream](const FFloatInterval& Range)
	{
		const float Speed = FMath::Lerp(Range.Min, Range.Max, Stream.FRand());
		return Stream.FRand() < 0.5f ? -Speed : Speed;
	};

	FCargoSpin Spin;
	Spin.StartRotation = FQuat(Stream.VRand(), Stream.FRandRange(0.0, UE_TWO_PI));
	Spin.SpinAxis = Stream.VRand();
	Spin.SpinDegS = RollSigned(SpinDegSRange);
	Spin.WobbleAxis = Stream.VRand();
	Spin.WobbleDegS = RollSigned(WobbleDegSRange);
	return Spin;
}

TArray<FFieldCargo> ACargoField::GenerateCargo(const TArray<FSphere>& Obstacles,
	const TArray<TInterval<double>>& SweptRadii) const
{
	using namespace CargoFieldPrivate;

	const FVector Centre = GetCentre();
	// An orbit keeps its radius, so one whose radius is outside every swept interval never meets that planet.
	const auto IsFree = [&](const FVector& Offset)
	{
		const double RadiusCm = Offset.Size();
		return IsClear(Centre + Offset, Obstacles) && !SweptRadii.ContainsByPredicate(
			[RadiusCm](const TInterval<double>& Swept) { return Swept.Contains(RadiusCm); });
	};
	TArray<FFieldCargo> Generated;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint32 CargoHash = HashCombine(GetTypeHash(Seed), GetTypeHash(Index));
		FRandomStream Stream(static_cast<int32>(CargoHash));
		FVector Offset;
		int32 Tries = 0;
		do
		{
			Offset = Stream.VRand() * GetShellRadius(Stream, MinRadiusCm, MaxRadiusCm);
			++Tries;
		}
		while (!IsFree(Offset) && Tries < MaxPlacementTries);
		if (!IsFree(Offset))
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

		FRandomStream LookStream(static_cast<int32>(HashCombine(CargoHash, GetTypeHash(1))));
		FFieldCargo& One = Generated.AddDefaulted_GetRef();
		One.Orbit = Orbit;
		One.Scale = FMath::Lerp(ScaleRange.Min, ScaleRange.Max, LookStream.FRand());
		One.Spin = RollSpin(LookStream);
	}
	return Generated;
}
