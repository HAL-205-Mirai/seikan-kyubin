#include "Stellar/Planet.h"

#include "Algo/MaxElement.h"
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
	float Radius = 0.f;
	for (const FPlanetVisualMesh& Body : BodyMeshes)
	{
		if (const UStaticMesh* Mesh = Body.Mesh->GetStaticMesh())
		{
			Radius = FMath::Max(Radius, static_cast<float>(Mesh->GetBounds().SphereRadius) * Body.RelativeSize);
		}
	}
	return Radius * Scale;
}

float APlanet::GetCollisionRadiusCm() const
{
	return GetBodyRadiusCm() * CollisionScale;
}

TOptional<float> APlanet::GetBaseRadiusCmFromClass(TSubclassOf<APlanet> PlanetClass)
{
	const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr;
	return Defaults && Defaults->VisualDefinition ? Defaults->VisualDefinition->LoadBodyRadiusCm() : TOptional<float>();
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
	DestroyVisualComponents();
	BodyMeshes.Add({PrimaryMesh, 1.f});
	if (!VisualDefinition)
	{
		return;
	}
	PrimaryMesh->SetStaticMesh(nullptr);
	PrimaryMesh->EmptyOverrideMaterials();
	bool bPrimaryMeshUsed = false;
	for (const FPlanetVisualLayer& Layer : VisualDefinition->Layers)
	{
		if (!Layer.bEnabled)
		{
			continue;
		}
		UStaticMesh* Mesh = Layer.Mesh.LoadSynchronous();
		if (bPrimaryMeshUsed)
		{
			BodyMeshes.Add({AddVisualMesh(Mesh), Layer.Scale});
		}
		else
		{
			PrimaryMesh->SetStaticMesh(Mesh);
			BodyMeshes[0].RelativeSize = Layer.Scale;
			bPrimaryMeshUsed = true;
		}
		BodyMeshes.Last().Mesh->SetMaterial(0, Layer.Material.LoadSynchronous());
	}
	const FPlanetVisualMesh* LargestBody = Algo::MaxElementBy(BodyMeshes, [](const FPlanetVisualMesh& Body)
	{
		const UStaticMesh* Mesh = Body.Mesh->GetStaticMesh();
		return Mesh ? Mesh->GetBounds().SphereRadius * Body.RelativeSize : 0.0;
	});
	ApplyGlowShells(LargestBody->Mesh->GetStaticMesh());
}

void APlanet::ApplyGlowShells(UStaticMesh* ShellMesh)
{
	UMaterialInterface* GlowMaterial = VisualDefinition->GlowMaterial.LoadSynchronous();
	if (!ShellMesh || !GlowMaterial)
	{
		return;
	}
	for (const FPlanetGlowShell& Shell : VisualDefinition->GlowShells)
	{
		if (!Shell.bEnabled || Shell.Extent <= 0.f)
		{
			continue;
		}
		UStaticMeshComponent* Component = AddVisualMesh(ShellMesh);
		Component->SetCastShadow(false);
		Component->SetReverseCulling(true);
		UMaterialInstanceDynamic* Material = Component->CreateDynamicMaterialInstance(0, GlowMaterial);
		Material->SetVectorParameterValue(TEXT("GlowColor"), Shell.Color);
		Material->SetScalarParameterValue(TEXT("GlowIntensity"), Shell.Intensity);
		Material->SetScalarParameterValue(TEXT("GlowPower"), Shell.Power);
		Material->SetScalarParameterValue(TEXT("GlowInnerRatio"), Shell.InnerRatio);
		Material->SetScalarParameterValue(TEXT("FadeStrength"), Shell.FadeStrength);
		GlowMeshes.Add({Component, Shell.Extent});
	}
}

void APlanet::DestroyVisualComponents()
{
	for (const TArray<FPlanetVisualMesh>* Meshes : {&BodyMeshes, &GlowMeshes})
	{
		for (const FPlanetVisualMesh& Visual : *Meshes)
		{
			if (Visual.Mesh != PrimaryMesh && IsValid(Visual.Mesh))
			{
				Visual.Mesh->DestroyComponent();
			}
		}
	}
	BodyMeshes.Reset();
	GlowMeshes.Reset();
}

UStaticMeshComponent* APlanet::AddVisualMesh(UStaticMesh* Mesh)
{
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetupAttachment(RotationPivot);
	Component->SetStaticMesh(Mesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	if (RotationPivot->IsRegistered())
	{
		Component->RegisterComponent();
	}
	return Component;
}

void APlanet::ApplyScaleAndCollision()
{
	SetActorScale3D(FVector::OneVector);
	for (const FPlanetVisualMesh& Body : BodyMeshes)
	{
		PlanetPrivate::FitCentered(*Body.Mesh, Scale * Body.RelativeSize);
	}
	const float BodyRadiusCm = GetBodyRadiusCm();
	for (const FPlanetVisualMesh& Glow : GlowMeshes)
	{
		const float ShellMeshRadiusCm = static_cast<float>(Glow.Mesh->GetStaticMesh()->GetBounds().SphereRadius);
		PlanetPrivate::FitCentered(*Glow.Mesh, Glow.RelativeSize * BodyRadiusCm / ShellMeshRadiusCm);
	}
	Collision->SetRelativeScale3D(FVector::OneVector);
	Collision->SetSphereRadius(GetCollisionRadiusCm());
	if (BodyRadiusCm <= 0.f && !bReportedMissingMesh)
	{
		bReportedMissingMesh = true;
		UE_LOG(LogStellarPlanet, Warning, TEXT("%s has no body mesh; body and collision radii are zero."), *GetName());
	}
}

void APlanet::PlaceAtInitialPhase()
{
	if (Orbit)
	{
		SetActorLocation(Orbit->GetOrbitPosition(InitialPhaseDeg));
	}
}
