#include "Stellar/Star.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Stellar/StellarOrbitMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogStellarStar, Log, All);

namespace StarPrivate
{
	// Brightness is pow(1 - (distance / radius)^2, exponent): 1 fades to the edge, so overlapping systems do not add up to more than one star.
	constexpr float FalloffExponent = 1.f;
}

AStar::AStar()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Root);
	Collision->SetCollisionProfileName(TEXT("BlockAll"));
	Collision->SetGenerateOverlapEvents(false);
	PrimaryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryMesh"));
	PrimaryMesh->SetupAttachment(Root);
	PrimaryMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrimaryMesh->SetGenerateOverlapEvents(false);
	// The light sits at the mesh's centre: a shadow from the mesh would block all of it.
	PrimaryMesh->SetCastShadow(false);
	LightSource = CreateDefaultSubobject<UPointLightComponent>(TEXT("LightSource"));
	LightSource->SetupAttachment(Root);
	LightSource->SetMobility(EComponentMobility::Movable);
}

void AStar::InitializeFromSystem(const FStarSpawnParams& Params)
{
	StarId = Params.StarId;
	Scale = Params.Scale;
	Light = Params.Light;
	bInitializedFromSystem = true;
}

float AStar::GetBodyRadiusCm() const
{
	const UStaticMesh* Mesh = PrimaryMesh->GetStaticMesh();
	return Mesh ? static_cast<float>(Mesh->GetBounds().SphereRadius) * Scale : 0.f;
}

void AStar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyScaleAndCollision();
	ApplyLight();
	if (bInitializedFromSystem)
	{
		OnInitializedFromSystem();
	}
}

void AStar::ApplyLight()
{
	LightSource->SetUseInverseSquaredFalloff(false);
	LightSource->SetLightFalloffExponent(StarPrivate::FalloffExponent);
	LightSource->SetIntensity(Light.Intensity);
	LightSource->SetLightColor(Light.Color);
	LightSource->SetAttenuationRadius(Light.AttenuationRadius);
	LightSource->SetCastShadows(Light.bCastShadows);
}

void AStar::ApplyScaleAndCollision()
{
	SetActorScale3D(FVector::OneVector);
	PrimaryMesh->SetRelativeScale3D(FVector(Scale));
	const UStaticMesh* Mesh = PrimaryMesh->GetStaticMesh();
	PrimaryMesh->SetRelativeLocation(Mesh
		? StellarOrbitMath::CenteredMeshOffset(Mesh->GetBounds().Origin, Scale) : FVector::ZeroVector);
	Collision->SetRelativeScale3D(FVector::OneVector);
	Collision->SetSphereRadius(GetBodyRadiusCm());
	if (!Mesh && !bReportedMissingMesh)
	{
		bReportedMissingMesh = true;
		UE_LOG(LogStellarStar, Warning, TEXT("%s has no PrimaryMesh; body radius is zero."), *GetName());
	}
}
