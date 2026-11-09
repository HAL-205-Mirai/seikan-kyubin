#include "Stellar/Planet.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogStellarPlanet, Log, All);

namespace PlanetPrivate
{
	void FitCentered(UStaticMeshComponent& Component, float ComponentScale)
	{
		Component.SetRelativeScale3D(FVector(ComponentScale));
		const UStaticMesh* Mesh = Component.GetStaticMesh();
		Component.SetRelativeLocation(Mesh
			? StellarOrbitMath::CenteredMeshOffset(Mesh->GetBounds().Origin, ComponentScale) : FVector::ZeroVector);
	}
}

APlanet::APlanet()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Root =CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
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
	return Defaults && Defaults->VisualDefinition
		? Defaults->VisualDefinition->LoadBodyRadiusCm(Defaults->VisualId) : TOptional<float>();
}

TArray<FPropertyTextFName> APlanet::GetVisualIdOptions() const
{
	return VisualDefinition ? VisualDefinition->GetVisualIdOptions() : TArray<FPropertyTextFName>();
}

void APlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisualDefinition();
	ApplyScaleAndCollision();
	PlaceAtInitialPhase();
}

void APlanet::BeginPlay()
{
	Super::BeginPlay();
	ElapsedS = 0.0;
	SetActorTickEnabled(HasMotion());
}

void APlanet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedS += DeltaSeconds;
	if (Orbit)
	{
		const double PhaseDeg = StellarOrbitMath::PhaseAt(InitialPhaseDeg, OrbitalSpeedDegS * TimeScale, ElapsedS);
		SetActorLocation(Orbit->GetOrbitPosition(static_cast<float>(PhaseDeg)));
	}
	RotationPivot->SetRelativeRotation(StellarOrbitMath::SpinAt(SpinAxis, SpinSpeedDegS * TimeScale, ElapsedS));
}

bool APlanet::HasMotion() const
{
	return TimeScale != 0.f && (OrbitalSpeedDegS != 0.f || SpinSpeedDegS != 0.f);
}

void APlanet::ApplyVisualDefinition()
{
	DestroyGlow();
	if (!VisualDefinition)
	{
		return;
	}
	PrimaryMesh->SetStaticMesh(nullptr);
	PrimaryMesh->EmptyOverrideMaterials();
	const FPlanetVisual* Visual = VisualDefinition->FindVisual(VisualId);
	if (!Visual)
	{
		if (!bReportedMissingVisual)
		{
			bReportedMissingVisual = true;
			UE_LOG(LogStellarPlanet, Warning, TEXT("%s: visual %s is not in %s."),
				*GetName(), *VisualId.ToString(), *VisualDefinition->GetName());
		}
		return;
	}
	UStaticMesh* Mesh = Visual->Mesh.LoadSynchronous();
	PrimaryMesh->SetStaticMesh(Mesh);
	PrimaryMesh->SetMaterial(0, Visual->Material.LoadSynchronous());
	ApplyGlow(Visual->Glow, Mesh, VisualDefinition->GlowMaterial.LoadSynchronous());
}

void APlanet::ApplyGlow(const FPlanetGlow& Glow, UStaticMesh* BodyMesh, UMaterialInterface* GlowMaterial)
{
	if (!Glow.bEnabled || Glow.Extent <= 0.f || !BodyMesh || !GlowMaterial)
	{
		return;
	}
	GlowMesh = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	GlowMesh->SetupAttachment(RotationPivot);
	GlowMesh->SetStaticMesh(BodyMesh);
	GlowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlowMesh->SetGenerateOverlapEvents(false);
	GlowMesh->SetCastShadow(false);
	GlowMesh->SetReverseCulling(true);
	UMaterialInstanceDynamic* Material = GlowMesh->CreateDynamicMaterialInstance(0, GlowMaterial);
	Material->SetVectorParameterValue(TEXT("GlowColor"), Glow.Color);
	Material->SetScalarParameterValue(TEXT("GlowIntensity"), Glow.Intensity);
	Material->SetScalarParameterValue(TEXT("GlowPower"), Glow.Power);
	Material->SetScalarParameterValue(TEXT("GlowInnerRatio"), Glow.InnerRatio);
	Material->SetScalarParameterValue(TEXT("FadeStrength"), Glow.FadeStrength);
	GlowExtent = Glow.Extent;
	if (RotationPivot->IsRegistered())
	{
		GlowMesh->RegisterComponent();
	}
}

void APlanet::DestroyGlow()
{
	if (IsValid(GlowMesh))
	{
		GlowMesh->DestroyComponent();
	}
	GlowMesh = nullptr;
}

void APlanet::ApplyScaleAndCollision()
{
	SetActorScale3D(FVector::OneVector);
	PlanetPrivate::FitCentered(*PrimaryMesh, Scale);
	if (GlowMesh)
	{
		PlanetPrivate::FitCentered(*GlowMesh, Scale * GlowExtent);
	}
	Collision->SetRelativeScale3D(FVector::OneVector);
	Collision->SetSphereRadius(GetCollisionRadiusCm());
	if (!PrimaryMesh->GetStaticMesh() && !bReportedMissingMesh)
	{
		bReportedMissingMesh = true;
		UE_LOG(LogStellarPlanet, Warning, TEXT("%s has no primary mesh; body and collision radii are zero."), *GetName());
	}
}

void APlanet::PlaceAtInitialPhase()
{
	if (Orbit)
	{
		SetActorLocation(Orbit->GetOrbitPosition(InitialPhaseDeg));
	}
}
