#include "World/PlanetActor.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/OrbitActor.h"
#include "World/SolarSystemLayout.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlanetActor, Log, All);

namespace PlanetActorPrivate
{
	const TCHAR* const BodyMeshPath =
		TEXT("/Game/Space_Creator_Pro/PlanetCreator_1_V2/Meshes/SM_PlanetUVSphere_1.SM_PlanetUVSphere_1");
	const TCHAR* const PlanetMaterialPath = TEXT("/Game/World/M_PlanetColor.M_PlanetColor");
	const TCHAR* const StarMaterialPath =
		TEXT("/Game/Space_Creator_Pro/Star_Creator/StarCreator_Update_1/Materials/Star/MI_Star.MI_Star");
	const TCHAR* const BaseColorParameterName = TEXT("BaseColor");

	/** Closer than this to the orbit centre, a dragged body has no reliable angle. */
	constexpr double MinimumRadiusForAngle = 1.0;
}

APlanetActor::APlanetActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// The collider is the root's sibling of the body, not its parent: the body carries the visual
	// scale and the collider stays at scale 1 with a radius in world units.
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Collider = CreateDefaultSubobject<USphereComponent>(TEXT("Collider"));
	Collider->SetupAttachment(Root);
	Collider->SetCollisionProfileName(TEXT("BlockAll"));
	Collider->SetGenerateOverlapEvents(false);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMeshFinder(PlanetActorPrivate::BodyMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlanetMaterialFinder(
		PlanetActorPrivate::PlanetMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StarMaterialFinder(
		PlanetActorPrivate::StarMaterialPath);

	Body->SetStaticMesh(BodyMeshFinder.Object);
	PlanetBaseMaterial = PlanetMaterialFinder.Object;
	StarMaterial = StarMaterialFinder.Object;

	if (!BodyMeshFinder.Object)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; bodies will render without a mesh."),
			PlanetActorPrivate::BodyMeshPath);
	}
	if (!PlanetBaseMaterial)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; planets keep their mesh material."),
			PlanetActorPrivate::PlanetMaterialPath);
	}
	if (!StarMaterial)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; the star keeps its mesh material."),
			PlanetActorPrivate::StarMaterialPath);
	}
}

void APlanetActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Attachment changes are legal here: construction owns the actor being built.
	SyncParentToOrbit();
	RefreshDerived();
}

void APlanetActor::BeginPlay()
{
	Super::BeginPlay();

	InitialAngleDegrees = OrbitAngleDegrees;
	RevolvedSeconds = 0.0;

	// The colour instance is transient, so the appearance is rebuilt here as well as the placement.
	SyncParentToOrbit();
	RefreshDerived();
}

void APlanetActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Orbit || OrbitalSpeedDegreesPerSecond == 0.f)
	{
		return;
	}

	// The revolution drives the transform only: OrbitAngleDegrees stays the authored angle so a
	// stop, a save or a preset write never inherits a running clock.
	RevolvedSeconds += DeltaSeconds;
	const float Angle = InitialAngleDegrees + OrbitalSpeedDegreesPerSecond * static_cast<float>(RevolvedSeconds);
	SetActorLocation(Orbit->GetPointAtAngle(Angle));
}

void APlanetActor::RefreshDerived()
{
	if (bIsRefreshing)
	{
		// Construction and the editor hooks can arrive nested; a second pass would only repeat the
		// placement that is already current.
		return;
	}
	TGuardValue<bool> RefreshScope(bIsRefreshing, true);

	ApplyAppearance();
	UpdateTickState();

	// A body that the author moved off its ring keeps that transform; a body that has never been
	// placed has no angle to keep, so the first refresh places it.
	if (bConstrainToOrbit || !bHasPlacedOnOrbit)
	{
		UpdatePlacement();
	}
}

void APlanetActor::CaptureAngleFromWorldLocation()
{
	if (!bConstrainToOrbit || !Orbit)
	{
		return;
	}

	const FVector Center = Orbit->GetActorLocation();
	if ((GetActorLocation() - Center).Size() < PlanetActorPrivate::MinimumRadiusForAngle)
	{
		return;
	}

	// The gizmo drag already owns the transaction, so this write neither opens one nor calls
	// Modify().
	OrbitAngleDegrees = static_cast<float>(SolarSystemLayout::OrbitAngleAtPoint(
		Center, Orbit->GetWorldOrbitNormal(), GetActorLocation()));
}

void APlanetActor::UpdatePlacement()
{
	// The orbit supplies the centre, the radius and the plane; the planet owns the angle.
	if (Orbit)
	{
		SetActorLocation(Orbit->GetPointAtAngle(OrbitAngleDegrees));
		bHasPlacedOnOrbit = true;
		LastPlacedWorldLocation = GetActorLocation();
		return;
	}

	// The same rule holds without an orbit: a body the author released keeps its transform, so it
	// stays where it was put instead of being dragged to the system origin on every refresh.
	if (!bConstrainToOrbit)
	{
		return;
	}

	// Without an orbit the body sits at the system origin. Relative zero is that origin: the same
	// frame the orbits resolve their centre in, so the star follows the system actor instead of
	// being left behind at the world origin.
	SetActorRelativeLocation(FVector::ZeroVector);
	bHasPlacedOnOrbit = false;
	LastPlacedWorldLocation = GetActorLocation();
}

void APlanetActor::SyncParentToOrbit()
{
	// Attachment is Outliner organisation only: the world position always comes from the orbit
	// math, never from the parent transform. Re-attaching when the parent already matches would
	// only churn the editor transaction.
	if (!Orbit)
	{
		// A cleared reference must not leave the body riding its old orbit around. Only an orbit
		// parent is dropped: the central body is parented to the system actor, which still carries it.
		if (Cast<AOrbitActor>(GetAttachParentActor()))
		{
			DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		}
		return;
	}

	if (GetAttachParentActor() == Orbit)
	{
		return;
	}

	AttachToActor(Orbit, FAttachmentTransformRules::KeepWorldTransform);
}

void APlanetActor::UpdateTickState()
{
	SetActorTickEnabled(Orbit != nullptr && OrbitalSpeedDegreesPerSecond != 0.f);
}

float APlanetActor::UniformScaleForRadius(const UStaticMeshComponent* BodyComponent, float VisualRadius)
{
	const UStaticMesh* Mesh = BodyComponent ? BodyComponent->GetStaticMesh() : nullptr;
	const float MeshRadius = Mesh ? static_cast<float>(Mesh->GetBounds().SphereRadius) : 0.0f;
	if (MeshRadius <= 0.0f || VisualRadius <= 0.0f)
	{
		UE_LOG(LogPlanetActor, Warning,
			TEXT("%s: mesh sphere radius %.3f with visual radius %.3f cannot be scaled; using scale 1."),
			*GetNameSafe(Mesh), MeshRadius, VisualRadius);
		return 1.0f;
	}
	return VisualRadius / MeshRadius;
}

void APlanetActor::ApplyAppearance()
{
	if (Body)
	{
		Body->SetRelativeLocation(FVector::ZeroVector);
		Body->SetRelativeScale3D(FVector(UniformScaleForRadius(Body, VisualRadius)));
		ApplyBodyMaterial();
	}

	if (Collider)
	{
		Collider->SetRelativeLocation(FVector::ZeroVector);
		Collider->SetSphereRadius(CollisionRadius);
	}
}

void APlanetActor::ApplyBodyMaterial()
{
	if (!Body)
	{
		return;
	}

	if (bIsStar)
	{
		if (StarMaterial)
		{
			Body->SetMaterial(0, StarMaterial);
		}
		return;
	}

	if (!ColorMaterial)
	{
		ColorMaterial = Body->CreateDynamicMaterialInstance(0, PlanetBaseMaterial);
		if (ColorMaterial)
		{
			// The instance is transient, so the editor-time material stays out of the level package
			// and BeginPlay rebuilds it.
			ColorMaterial->SetFlags(RF_Transient);
		}
	}
	if (!ColorMaterial)
	{
		return;
	}

	// A dynamic instance without the parameter override renders exactly as its parent, so no
	// fallback material asset is needed when the parameter name does not exist.
	FLinearColor CurrentColor;
	if (ColorMaterial->GetVectorParameterValue(
			FMaterialParameterInfo(PlanetActorPrivate::BaseColorParameterName), CurrentColor))
	{
		ColorMaterial->SetVectorParameterValue(PlanetActorPrivate::BaseColorParameterName, Color);
	}
	else if (!bReportedMissingBaseColor)
	{
		bReportedMissingBaseColor = true;
		UE_LOG(LogPlanetActor, Warning, TEXT("%s has no %s vector parameter; planet colors are not applied."),
			*GetNameSafe(PlanetBaseMaterial), PlanetActorPrivate::BaseColorParameterName);
	}

	Body->SetMaterial(0, ColorMaterial);
}

#if WITH_EDITOR
void APlanetActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);

	// The drag writes the angle, then the refresh snaps the body onto the ring at that angle.
	CaptureAngleFromWorldLocation();
	RefreshDerived();
}

void APlanetActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// A Details panel edit never moves the actor, so PostEditMove() does not cover the orbit
	// reference, the angle, the radii, the colour or the star flag. The property change already
	// owns its transaction, so the attachment sync is safe here.
	SyncParentToOrbit();
	RefreshDerived();
}

void APlanetActor::PostEditUndo()
{
	Super::PostEditUndo();

	// An undone angle change restores no transform, so re-deriving the angle from an unchanged
	// location would overwrite the value undo just restored. Only a restored transform carries a
	// new angle.
	if (!GetActorLocation().Equals(LastPlacedWorldLocation, UE_KINDA_SMALL_NUMBER))
	{
		CaptureAngleFromWorldLocation();
	}
	RefreshDerived();
}
#endif
