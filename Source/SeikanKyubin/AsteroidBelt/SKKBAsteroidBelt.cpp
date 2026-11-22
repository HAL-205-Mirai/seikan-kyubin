#include "AsteroidBelt/SKKBAsteroidBelt.h"

#include "AsteroidBelt/SKKBAsteroid.h"
#include "Breakable/SKKBBreakableComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarBodyPaths.h"
#include "Stellar/StellarSystemActor.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKKBAsteroidBelt, Log, All);

namespace SKKBAsteroidBeltPrivate
{
	UStaticMesh* FallbackSphere()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}
#if WITH_EDITOR
	/** The range lines' colour and resolution, as in the cargo field's preview. */
	const FLinearColor RangeColour(0.2f, 0.8f, 1.f);
	constexpr int32 RangeSegments = 24;
	constexpr int32 RangeSides = 64;

#endif
}

#if !UE_BUILD_SHIPPING
namespace SKKBAsteroidBeltPrivate
{
	void AsteroidBeltRestoreCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("skkb.AsteroidBelt.Restore: PIE or a game world only; start PIE to restore the belt"));
			return;
		}
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: skkb.AsteroidBelt.Restore"));
			return;
		}
		int32 Belts = 0;
		for (TActorIterator<ASKKBAsteroidBelt> It(World); It; ++It)
		{
			It->RestoreAll();
			++Belts;
		}
		Out.Logf(TEXT("skkb.AsteroidBelt.Restore: %d belt(s)"), Belts);
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice AsteroidBeltRestoreConsoleCommand(
		TEXT("skkb.AsteroidBelt.Restore"),
		TEXT("skkb.AsteroidBelt.Restore: restores every asteroid of every belt in the world."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&AsteroidBeltRestoreCommand));
}
#endif

ASKKBAsteroidBelt::ASKKBAsteroidBelt()
{
	PrimaryActorTick.bCanEverTick = true;
	// The belt moves and spins this frame's rocks before the physics step, so the ship's breaker (TG_PostPhysics)
	// sweeps the rocks where the player saw them.
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

#if WITH_EDITORONLY_DATA
	EditorLines = CreateEditorOnlyDefaultSubobject<ULineBatchComponent>(TEXT("EditorLines"));
	if (EditorLines)
	{
	EditorLines->SetupAttachment(GetRootComponent());
	EditorLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorLines->SetGenerateOverlapEvents(false);
	EditorLines->SetCastShadow(false);
	EditorLines->SetHiddenInGame(true);
	EditorLines->PrimaryComponentTick.bCanEverTick = false;
	EditorLines->bIsEditorOnly = true;
	}
#endif

	AsteroidClass = ASKKBAsteroid::StaticClass();
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Small(TEXT("/Game/Asteroids/SM_SKKBAsteroidSmall.SM_SKKBAsteroidSmall"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Medium(TEXT("/Game/Asteroids/SM_SKKBAsteroidMedium.SM_SKKBAsteroidMedium"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Large(TEXT("/Game/Asteroids/SM_SKKBAsteroidLarge.SM_SKKBAsteroidLarge"));
	for (const TPair<UStaticMesh*, FLinearColor>& Entry : {
		TPair<UStaticMesh*, FLinearColor>(Small.Object, FLinearColor(0.3072f, 0.2360f, 0.1942f)),
		TPair<UStaticMesh*, FLinearColor>(Medium.Object, FLinearColor(0.2285f, 0.1787f, 0.1563f)),
		TPair<UStaticMesh*, FLinearColor>(Large.Object, FLinearColor(0.1122f, 0.1146f, 0.1366f)) })
	{
		FSKKBRockLook& Look = Looks.AddDefaulted_GetRef();
		Look.Mesh = Entry.Key;
		Look.BurstColor = Entry.Value;
	}

	// The layout's start values live in one place; the actor only copies them.
	const FSKKBBeltLayoutParams LayoutDefaults = MakeDefaultBeltParams();
	Shape = LayoutDefaults.Shape;
	InnerRadiusCm = LayoutDefaults.InnerRadiusCm;
	OuterRadiusCm = LayoutDefaults.OuterRadiusCm;
	HalfHeightCm = LayoutDefaults.HalfHeightCm;
	BoxExtentCm = LayoutDefaults.BoxExtentCm;
	SphereInnerRadiusCm = LayoutDefaults.SphereInnerRadiusCm;
	SphereOuterRadiusCm = LayoutDefaults.SphereOuterRadiusCm;
	Count = LayoutDefaults.Count;
	Seed = LayoutDefaults.Seed;
	Sizes = LayoutDefaults.Sizes;
	DenseArcCount = LayoutDefaults.DenseArcCount;
	DenseArcRocks = LayoutDefaults.DenseArcRocks;
	DenseArcSpacingCm = LayoutDefaults.DenseArcSpacingCm;
	ClearanceCm = LayoutDefaults.ClearanceCm;
	MaxPlacementTries = LayoutDefaults.MaxPlacementTries;
}

void ASKKBAsteroidBelt::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	CacheBaseTransform();
	UpdateCentreTickPrerequisite();
	RefreshPreview();
}

void ASKKBAsteroidBelt::BeginPlay()
{
	Super::BeginPlay();

	CacheBaseTransform();
	UpdateCentreTickPrerequisite();
	OrbitAngleRad = 0.f;
	const TArray<FSKKBBeltRock> Generated = GenerateRocks();
	SetActorTransform(GetBeltFrame());
	SpawnRocks(Generated);
	TryBindPlayerShip();
}

void ASKKBAsteroidBelt::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Centre = TickCentre.Get()) RemoveTickPrerequisiteActor(Centre);
	if (ASKKBShipPawn* Ship = BoundShip.Get())
	{
		Ship->OnReset.RemoveDynamic(this, &ASKKBAsteroidBelt::RestoreAll);
	}
	BoundShip = nullptr;
	for (ASKKBAsteroid* Rock : Rocks)
	{
		if (IsValid(Rock) && !Rock->IsActorBeingDestroyed())
		{
			Rock->Destroy();
		}
	}
	Rocks.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASKKBAsteroidBelt::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TryBindPlayerShip();
	UpdateCentreTickPrerequisite();

	// A box never turns and never follows anything: its own transform is its frame. The ring and the sphere follow
	// the centre (it may move) and turn about it; OrbitPeriodS 0 only stops the turn.
	if (Shape != ESKKBBeltShape::Box)
	{
		if (OrbitPeriodS > 0.f)
		{
			OrbitAngleRad = FMath::Fmod(OrbitAngleRad + UE_TWO_PI * DeltaSeconds / OrbitPeriodS, UE_TWO_PI);
		}
		SetActorLocationAndRotation(GetCentre(), GetFrameRotation() * FQuat(FVector::UpVector, OrbitAngleRad));
	}

	for (ASKKBAsteroid* Rock : Rocks)
	{
		if (IsValid(Rock))
		{
			Rock->AdvanceSpin(DeltaSeconds);
		}
	}
}

void ASKKBAsteroidBelt::RestoreAll()
{
	for (ASKKBAsteroid* Rock : Rocks)
	{
		if (IsValid(Rock) && Rock->Breakable)
		{
			Rock->Breakable->Restore();
		}
	}
}

void ASKKBAsteroidBelt::TryBindPlayerShip()
{
	ASKKBShipPawn* PlayerShip = ASKKBShipPawn::GetPlayerShip(this);
	if (BoundShip.Get() == PlayerShip)
	{
		return;
	}
	if (ASKKBShipPawn* Old = BoundShip.Get()) Old->OnReset.RemoveDynamic(this, &ASKKBAsteroidBelt::RestoreAll);
	if (PlayerShip) PlayerShip->OnReset.AddDynamic(this, &ASKKBAsteroidBelt::RestoreAll);
	BoundShip = PlayerShip;
}

void ASKKBAsteroidBelt::UpdateCentreTickPrerequisite()
{
	AActor* Centre = const_cast<AActor*>(FindCentreActor());
	if (Centre == this) Centre = nullptr;
	if (TickCentre.Get() == Centre) return;
	if (AActor* Old = TickCentre.Get()) RemoveTickPrerequisiteActor(Old);
	if (Centre) AddTickPrerequisiteActor(Centre);
	TickCentre = Centre;
}

void ASKKBAsteroidBelt::CacheBaseTransform()
{
	BaseLocation = GetActorLocation();
	BaseRotation = GetActorQuat();
}

FTransform ASKKBAsteroidBelt::GetBeltFrame() const
{
	if (Shape == ESKKBBeltShape::Box)
	{
		return FTransform(BaseRotation, BaseLocation);
	}
	return FTransform(GetFrameRotation() * FQuat(FVector::UpVector, OrbitAngleRad), GetCentre());
}

FVector ASKKBAsteroidBelt::GetCentre() const
{
	if (Shape == ESKKBBeltShape::Box)
	{
		return BaseLocation;
	}
	if (StellarSystem)
	{
		const AStar* Star = FindBeltStar();
		return Star ? Star->GetActorLocation() : StellarSystem->GetActorLocation();
	}
	return BaseLocation;
}

FQuat ASKKBAsteroidBelt::GetFrameRotation() const
{
	// Never the star's own rotation: the star spins, and the belt must not turn with it.
	return StellarSystem ? StellarSystem->GetActorQuat() : BaseRotation;
}

AStar* ASKKBAsteroidBelt::FindBeltStar() const
{
	if (!StellarSystem)
	{
		return nullptr;
	}
	if (!StarId.IsNone())
	{
		return StellarSystem->FindStar(StarId);
	}
	// None means the system's only star; a system with none or several leaves the frame on the system actor.
	AStar* OnlyStar = nullptr;
	int32 StarCount = 0;
	for (TActorIterator<AStar> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() != StellarSystem.Get())
		{
			continue;
		}
		++StarCount;
		OnlyStar = *It;
	}
	return StarCount == 1 ? OnlyStar : nullptr;
}

const AActor* ASKKBAsteroidBelt::FindCentreActor() const
{
	if (Shape == ESKKBBeltShape::Box || !StellarSystem)
	{
		return this;
	}
	if (const AStar* Star = FindBeltStar())
	{
		return Star;
	}
	return StellarSystem.Get();
}

FSKKBBeltLayoutParams ASKKBAsteroidBelt::MakeLayoutParams() const
{
	FSKKBBeltLayoutParams Params;
	Params.Shape = Shape;
	Params.InnerRadiusCm = InnerRadiusCm;
	Params.OuterRadiusCm = OuterRadiusCm;
	Params.HalfHeightCm = HalfHeightCm;
	Params.BoxExtentCm = BoxExtentCm;
	Params.SphereInnerRadiusCm = SphereInnerRadiusCm;
	Params.SphereOuterRadiusCm = SphereOuterRadiusCm;
	Params.Count = Count;
	Params.Seed = Seed;
	Params.Sizes = Sizes;
	Params.DenseArcCount = DenseArcCount;
	Params.DenseArcRocks = DenseArcRocks;
	Params.DenseArcSpacingCm = DenseArcSpacingCm;
	Params.ClearanceCm = ClearanceCm;
	Params.MaxPlacementTries = MaxPlacementTries;
	Params.MeshCount = FMath::Max(Looks.Num(), 1);
	return Params;
}

TArray<FSphere> ASKKBAsteroidBelt::GatherObstacles(const FTransform& Frame) const
{
	TArray<FSphere> Obstacles;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Obstacles;
	}

	const auto AddBody = [&Obstacles, &Frame](const AActor& Body, const float RadiusCm)
	{
		Obstacles.Emplace(Frame.InverseTransformPosition(Body.GetActorLocation()), RadiusCm);
	};
	for (const APlanet* Planet : TActorRange<APlanet>(World))
	{
		AddBody(*Planet, Planet->GetBodyRadiusCm());
	}
	for (const AStar* Star : TActorRange<AStar>(World))
	{
		AddBody(*Star, Star->GetBodyRadiusCm());
	}
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		AddBody(**It, PlayerStartClearanceCm);
	}

	// A box does not turn, so a moving body reaches every point of its path: cover the path with spheres. A ring or a
	// sphere turns about the centre, so the distances in GatherSweptRadii rule out the whole path instead.
	if (Shape == ESKKBBeltShape::Box)
	{
		const auto AddPathSamples = [&Obstacles, &Frame](const AActor& Body, const float BodyRadiusCm)
		{
			const TArray<FVector> Path = StellarBodyPaths::SampleBodyPath(Body);
			if (Path.Num() < 2)
			{
				return;
			}
			for (int32 Index = 0; Index < Path.Num(); ++Index)
			{
				// A full adjacent chord conservatively covers the sampled arc, including its midpoint.
				const double HalfSpacingCm = FMath::Max(FVector::Dist(Path[Index], Path[(Index + 1) % Path.Num()]),
					FVector::Dist(Path[Index], Path[(Index + Path.Num() - 1) % Path.Num()]));
				Obstacles.Emplace(Frame.InverseTransformPosition(Path[Index]),
					BodyRadiusCm + HalfSpacingCm);
			}
		};
		for (const APlanet* Planet : TActorRange<APlanet>(World))
		{
			AddPathSamples(*Planet, Planet->GetBodyRadiusCm());
		}
		for (const AStar* Star : TActorRange<AStar>(World))
		{
			AddPathSamples(*Star, Star->GetBodyRadiusCm());
		}
	}
	return Obstacles;
}

TArray<FSKKBBeltRock> ASKKBAsteroidBelt::GenerateRocks() const
{
	const FTransform Frame = GetBeltFrame();
	const TArray<FSphere> Obstacles = GatherObstacles(Frame);

	TArray<TInterval<double>> SweptRadii;
	if (Shape != ESKKBBeltShape::Box)
	{
		if (const UWorld* World = GetWorld())
		{
			const AActor* CentreActor = FindCentreActor();
			const AActor& Centre = CentreActor ? *CentreActor : *this;
			const TArray<FVector> CentrePath = StellarBodyPaths::SampleBodyPath(Centre);
			SweptRadii = StellarBodyPaths::GatherSweptRadii(*World, CentreActor, CentrePath, ClearanceCm,
				OrbitPeriodS > 0.f);
			if (OrbitPeriodS > 0.f || CentrePath.Num() > 1)
			{
				for (const APlayerStart* Start : TActorRange<APlayerStart>(World))
				{
					TInterval<double> Band;
					for (const FVector& Point : CentrePath) Band.Include(FVector::Dist(Point, Start->GetActorLocation()));
					Band.Expand(FMath::Max(0.f, PlayerStartClearanceCm) + FMath::Max(0.f, ClearanceCm));
					SweptRadii.Add(Band);
				}
			}
		}
	}

	int32 Skipped = 0;
	FString Notes;
	const TArray<FSKKBBeltRock> Placed = GenerateBeltLayout(MakeLayoutParams(), Obstacles, SweptRadii,
		SpinRadSRange, &Skipped, &Notes);
	if (Skipped > 0)
	{
		const FString SkipNote = FString::Printf(TEXT("%d of %d rocks found no free point."), Skipped,
			FMath::Max(Count, 0));
		Notes = Notes.IsEmpty() ? SkipNote : Notes + TEXT("\n") + SkipNote;
	}
	if (!Notes.IsEmpty())
	{
		UE_LOG(LogSKKBAsteroidBelt, Warning, TEXT("%s: %s"), *GetName(), *Notes);
	}
	return Placed;
}

void ASKKBAsteroidBelt::SpawnRocks(const TArray<FSKKBBeltRock>& Generated)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UClass* Class = AsteroidClass ? AsteroidClass.Get() : ASKKBAsteroid::StaticClass();
	for (const FSKKBBeltRock& GeneratedRock : Generated)
	{
		const FTransform SpawnTransform(GetActorQuat(), GetActorTransform().TransformPosition(GeneratedRock.LocalCm));
		ASKKBAsteroid* Rock = World->SpawnActorDeferred<ASKKBAsteroid>(Class, SpawnTransform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Rock)
		{
			continue;
		}
		Rock->AttachToActor(this, FAttachmentTransformRules::KeepRelativeTransform);
		// The whole relative transform, not just the location: the rock was spawned with the belt's own transform, and
		// keeping that as its relative rotation would turn it by the frame twice (the preview turns it once).
		Rock->SetActorRelativeTransform(FTransform(GeneratedRock.LocalCm));
		FSKKBRockLook Look = Looks.IsValidIndex(GeneratedRock.MeshIndex) ? Looks[GeneratedRock.MeshIndex] : FSKKBRockLook();
		if (!Look.Mesh)
		{
			Look.Mesh = SKKBAsteroidBeltPrivate::FallbackSphere();
			if (!bWarnedMissingLook)
			{
				UE_LOG(LogSKKBAsteroidBelt, Warning, TEXT("%s: missing rock mesh; using the engine sphere"), *GetName());
				bWarnedMissingLook = true;
			}
		}
		Rock->SetRock(Look, GeneratedRock.RadiusCm, GeneratedRock.Rotation,
			GeneratedRock.SpinAxis, GeneratedRock.SpinRadS);
		Rock->Mesh->SetCachedMaxDrawDistance(MaxDrawDistanceCm);
		Rock->FinishSpawning(SpawnTransform);
		// A test world has not begun play, so a spawned actor would never begin; a running game already began it.
		Rock->DispatchBeginPlay();
		Rocks.Add(Rock);
	}
}

void ASKKBAsteroidBelt::RefreshPreview()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld()) return;
	const int32 LookCount = FMath::Max(Looks.Num(), 1);
	if (Previews.Num() != LookCount)
	{
		for (UInstancedStaticMeshComponent* OldPreview : Previews)
		{
			if (OldPreview)
			{
				OldPreview->DestroyComponent();
			}
		}
		Previews.Reset();
		for (int32 Index = 0; Index < LookCount; ++Index)
		{
			// An auto name: a rebuilt component must never collide with a destroyed one's name.
			UInstancedStaticMeshComponent* Preview = NewObject<UInstancedStaticMeshComponent>(this, NAME_None,
				RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
			Preview->SetupAttachment(GetRootComponent());
			Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Preview->SetGenerateOverlapEvents(false);
			Preview->SetCanEverAffectNavigation(false);
			Preview->SetHiddenInGame(true);
			Preview->bIsEditorOnly = true;
			Preview->RegisterComponent();
			Previews.Add(Preview);
		}
	}

	const TArray<FSKKBBeltRock> Generated = (bDrawPreview || bDrawRange) ? GenerateRocks() : TArray<FSKKBBeltRock>();
	DrawPreview(Generated);
	DrawEditorLines();
#endif
}

#if WITH_EDITOR
void ASKKBAsteroidBelt::DrawPreview(const TArray<FSKKBBeltRock>& Generated)
{
	for (int32 Index = 0; Index < Previews.Num(); ++Index)
	{
		UInstancedStaticMeshComponent* Preview = Previews[Index];
		if (!Preview)
		{
			continue;
		}
		Preview->ClearInstances();
		Preview->SetVisibility(bDrawPreview);
		Preview->SetCullDistances(0, FMath::RoundToInt(MaxDrawDistanceCm));
		const FSKKBRockLook& Look = Looks.IsValidIndex(Index) ? Looks[Index] : FSKKBRockLook();
		Preview->SetStaticMesh(Look.Mesh ? Look.Mesh.Get() : SKKBAsteroidBeltPrivate::FallbackSphere());
		Preview->SetMaterial(0, Look.Material);
	}
	if (!bDrawPreview)
	{
		return;
	}

	const FTransform Frame = GetBeltFrame();
	for (const FSKKBBeltRock& Rock : Generated)
	{
		if (!Previews.IsValidIndex(Rock.MeshIndex) || !Previews[Rock.MeshIndex])
		{
			continue;
		}
		UInstancedStaticMeshComponent* Preview = Previews[Rock.MeshIndex];
		if (const UStaticMesh* Mesh = Preview->GetStaticMesh())
		{
			// The same transform the asteroid builds, so the preview shows exactly what play spawns: the mesh transform
			// is relative to the rock, so it comes first in UE's composition (child * parent).
			const FTransform RockTransform(Frame.GetRotation() * Rock.Rotation, Frame.TransformPosition(Rock.LocalCm));
			Preview->AddInstance(SKKBAsteroidMeshTransform(Mesh->GetBounds(), Rock.RadiusCm) * RockTransform, true);
		}
	}
}

void ASKKBAsteroidBelt::DrawEditorLines()
{
	using namespace SKKBAsteroidBeltPrivate;

	if (!EditorLines)
	{
		return;
	}
	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	EditorLines->Flush();
	EditorLines->SetVisibility(bDrawRange);
	if (bDrawRange)
	{
		const FTransform Frame = GetBeltFrame();
		const FVector Centre = Frame.GetLocation();
		const FQuat Rotation = Frame.GetRotation();
		switch (Shape)
		{
		case ESKKBBeltShape::Box:
			EditorLines->DrawBox(Centre, BoxExtentCm, Rotation, RangeColour, 0.f, SDPG_World, 0.f);
			break;
		case ESKKBBeltShape::Sphere:
			EditorLines->DrawSphere(Centre, SphereOuterRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
			if (SphereInnerRadiusCm > 0.f)
			{
				EditorLines->DrawSphere(Centre, SphereInnerRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
			}
			break;
		case ESKKBBeltShape::Ring:
		default:
			EditorLines->DrawCircle(Centre, Rotation.GetAxisX(), Rotation.GetAxisY(), RangeColour, InnerRadiusCm,
				RangeSides, SDPG_World);
			EditorLines->DrawCircle(Centre, Rotation.GetAxisX(), Rotation.GetAxisY(), RangeColour, OuterRadiusCm,
				RangeSides, SDPG_World);
			break;
		}
	}
	// DrawLine does not recompute bounds, so without this the proxy is culled once the actor is out of view.
	EditorLines->UpdateBounds();
}
#endif
