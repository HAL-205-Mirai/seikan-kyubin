#include "Stellar/Planet.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstance.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogStellarPlanet, Log, All);

APlanet::APlanet()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Root);
	Collision->SetCollisionProfileName(TEXT("BlockAll"));
	Collision->SetGenerateOverlapEvents(false);
	RotationPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RotationPivot"));
	RotationPivot->SetupAttachment(Root);
	PrimaryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryMesh"));
	PrimaryMesh->SetupAttachment(RotationPivot);
	PrimaryMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrimaryMesh->SetGenerateOverlapEvents(false);
}

void APlanet::InitializeFromSystem(const FPlanetSpawnParams& Params)
{
	PlanetId = Params.PlanetId;
	Orbit = Params.Orbit;
	TimeScale = Params.TimeScale;
	InitialPhaseDeg = Params.InitialPhaseDeg;
	OrbitalSpeedDegS = Params.OrbitalSpeedDegS;
	SpinAxis = Params.SpinAxis;
	SpinSpeedDegS = Params.SpinSpeedDegS;
	Scale = Params.Scale;
	CollisionScale = Params.CollisionScale;
	OnInitializedFromSystem();
	ApplyVisualDefinition();
	ApplyScaleAndCollision();
	PlaceAtInitialPhase();
}

float APlanet::GetBodyRadiusCm() const
{
	const UStaticMesh* Mesh = PrimaryMesh->GetStaticMesh();
	return Mesh ? static_cast<float>(Mesh->GetBounds().SphereRadius) * Scale : 0.f;
}

float APlanet::GetCollisionRadiusCm() const
{
	return GetBodyRadiusCm() * CollisionScale;
}

TOptional<float> APlanet::GetBaseRadiusCmFromClass(TSubclassOf<APlanet> PlanetClass)
{
	const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr;
	if (Defaults && Defaults->VisualDefinition)
	{
		const TOptional<FBoxSphereBounds> Bounds = Defaults->VisualDefinition->LoadMeshBounds();
		if (Bounds.IsSet())
		{
			return static_cast<float>(Bounds->SphereRadius);
		}
	}
	return {};
}

void APlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisualDefinition();
	ApplyScaleAndCollision();
	PlaceAtInitialPhase();
}

void APlanet::ApplyVisualDefinition()
{
	if (!VisualDefinition)
	{
		return;
	}
	PrimaryMesh->SetStaticMesh(VisualDefinition->PrimaryMesh.LoadSynchronous());
	// Replacing a definition with fewer slots must not retain the previous material overrides.
	PrimaryMesh->EmptyOverrideMaterials();
	for (int32 Slot = 0; Slot < VisualDefinition->Materials.Num(); ++Slot)
	{
		PrimaryMesh->SetMaterial(Slot, VisualDefinition->Materials[Slot].LoadSynchronous());
	}
}

void APlanet::ApplyScaleAndCollision()
{
	SetActorScale3D(FVector::OneVector);
	PrimaryMesh->SetRelativeScale3D(FVector(Scale));
	const UStaticMesh* Mesh = PrimaryMesh->GetStaticMesh();
	PrimaryMesh->SetRelativeLocation(Mesh
		? StellarOrbitMath::CenteredMeshOffset(Mesh->GetBounds().Origin, Scale) : FVector::ZeroVector);
	Collision->SetRelativeScale3D(FVector::OneVector);
	Collision->SetSphereRadius(GetCollisionRadiusCm());
	if (!Mesh && !bReportedMissingMesh)
	{
		bReportedMissingMesh = true;
		UE_LOG(LogStellarPlanet, Warning, TEXT("%s has no PrimaryMesh; body and collision radii are zero."), *GetName());
	}
}

void APlanet::PlaceAtInitialPhase()
{
	if (Orbit)
	{
		SetActorLocation(Orbit->GetOrbitPosition(InitialPhaseDeg));
	}
}
