#include "Stellar/Star.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Stellar/StellarCollision.h"
#include "Stellar/StellarOrbitMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogStellarStar, Log, All);

namespace StarPrivate
{
	// Brightness is pow(1 - (distance / radius)^2, exponent): 1 fades to the edge, so overlapping systems do not add up to more than one star.
	constexpr float FalloffExponent = 1.f;
}

AStar::AStar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Root);
	Collision->SetCollisionProfileName(StellarCollision::ProfileName);
	Collision->SetGenerateOverlapEvents(false);
	RotationPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RotationPivot"));
	RotationPivot->SetupAttachment(Root);
	PrimaryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryMesh"));
	PrimaryMesh->SetupAttachment(RotationPivot);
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
	Motion = Params.Motion;
	TimeScale = Params.TimeScale;
	SystemTransform = Params.SystemTransform;
	// Read here, not at BeginPlay: the cargo field's editor preview samples the orbit before play.
	SystemLocalLocation = SystemTransform.InverseTransformPositionNoScale(GetActorLocation());
	bInitializedFromSystem = true;
}

void AStar::BeginPlay()
{
	Super::BeginPlay();
	ElapsedS = 0.0;
	SetActorTickEnabled(HasMotion());
}

void AStar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedS += DeltaSeconds;
	if (Motion.OrbitalSpeedDegS != 0.f)
	{
		const FVector LocalLocation = StellarOrbitMath::RevolveAroundUp(SystemLocalLocation, Motion.OrbitalSpeedDegS * TimeScale, ElapsedS);
		SetActorLocation(SystemTransform.TransformPositionNoScale(LocalLocation));
	}
	RotationPivot->SetRelativeRotation(PivotRotationAt(ElapsedS));
}

bool AStar::HasMotion() const
{
	return TimeScale != 0.f && (Motion.SpinSpeedDegS != 0.f || Motion.SwayAmplitudeDeg > 0.f || Motion.OrbitalSpeedDegS != 0.f);
}

bool AStar::HasOrbitalMotion() const
{
	return TimeScale != 0.f && Motion.OrbitalSpeedDegS != 0.f;
}

FVector AStar::GetOrbitPosition(double AngleDeg) const
{
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(AngleDeg));
	return SystemTransform.TransformPositionNoScale(Turn.RotateVector(SystemLocalLocation));
}

FQuat AStar::PivotRotationAt(double Seconds) const
{
	return Motion.SwayAmplitudeDeg > 0.f
		? StellarOrbitMath::SwayAt(Motion.SpinAxis, Motion.SwayAmplitudeDeg, Motion.SwayPeriodS, Seconds * TimeScale)
		: StellarOrbitMath::SpinAt(Motion.SpinAxis, Motion.SpinSpeedDegS * TimeScale, Seconds);
}

FStarLightSource AStar::GetLightSource() const
{
	return {GetActorLocation(), FVector(Light.Color * Light.Intensity)};
}

FVector AStar::GetIlluminanceAt(const FVector& Location) const
{
	return StarLightMath::AttenuatedIlluminance(GetLightSource(), Light.AttenuationRadius, StarPrivate::FalloffExponent, Location);
}

float AStar::GetBodyRadiusCm() const
{
	const UStaticMesh* Mesh = PrimaryMesh->GetStaticMesh();
	return Mesh ? static_cast<float>(Mesh->GetBounds().SphereRadius) * Scale : 0.f;
}

TOptional<float> AStar::GetBaseRadiusCmFromClass(TSubclassOf<AStar> StarClass)
{
	const AStar* Defaults = StarClass ? StarClass->GetDefaultObject<AStar>() : nullptr;
	const UStaticMesh* Mesh = Defaults ? Defaults->PrimaryMesh->GetStaticMesh() : nullptr;
	return Mesh ? TOptional<float>(static_cast<float>(Mesh->GetBounds().SphereRadius)) : TOptional<float>();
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
