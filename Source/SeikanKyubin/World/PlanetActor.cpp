#include "World/PlanetActor.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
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
	const TCHAR* const GlowMaterialPath = TEXT("/Game/World/M_PlanetGlow.M_PlanetGlow");
	const TCHAR* const GlowColorParameterName = TEXT("GlowColor");
	const TCHAR* const GlowIntensityParameterName = TEXT("GlowIntensity");
	const TCHAR* const GlowPowerParameterName = TEXT("GlowPower");
	const TCHAR* const GlowInnerRatioParameterName = TEXT("GlowInnerRatio");
	const TCHAR* const FadeStrengthParameterName = TEXT("FadeStrength");
	const TCHAR* const CaptureSettingsPath = TEXT("/Game/World/DA_PlanetCapture.DA_PlanetCapture");
	const TCHAR* const ImpulseMaterialPath = TEXT("/Game/World/M_PlanetImpulse.M_PlanetImpulse");

	/** The impulse shell sits just outside the body, so it draws over the surface without fighting it for depth. */
	constexpr float ImpulseShellExtent = 1.01f;

	/** Custom primitive data slots M_PlanetImpulse reads. */
	constexpr int32 ImpulseHitDirectionIndex = 0;
	constexpr int32 ImpulseStartTimeIndex = 3;
	constexpr int32 ImpulseDurationIndex = 4;
	constexpr int32 ImpulseMaxAngleIndex = 5;
	constexpr int32 ImpulseWidthIndex = 6;

	/** Closer than this to the orbit centre, a dragged body has no reliable angle. */
	constexpr double MinimumRadiusForAngle = 1.0;

	/**
	 * A glow shell reuses the body mesh, so the mask's sphere assumption holds at the body's own
	 * tessellation. These flags are set once here rather than on every refresh, so they never churn
	 * the package.
	 */
	void ConfigureGlowShell(UStaticMeshComponent& Shell, UStaticMesh* Mesh)
	{
		Shell.SetStaticMesh(Mesh);
		Shell.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell.SetGenerateOverlapEvents(false);
		Shell.SetCastShadow(false);
		Shell.SetReverseCulling(true);
	}

#if !UE_BUILD_SHIPPING
	// Planets rarely tick, so the change callback, not a per-frame read, applies the new value.
	int32 ShowCaptureSphere = 0;
	FAutoConsoleVariableRef CVarShowCaptureSphere(
		TEXT("seikan.Planet.ShowCaptureSphere"), ShowCaptureSphere,
		TEXT("1: draws every planet's cargo capture sphere in play."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable*)
		{
			for (TObjectIterator<APlanetActor> It; It; ++It)
			{
				It->ApplyCaptureSphereVisibility();
			}
		}));
#endif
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

	CaptureSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CaptureSphere"));
	CaptureSphere->SetupAttachment(Root);
	CaptureSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CaptureSphere->SetGenerateOverlapEvents(false);
	CaptureSphere->SetCanEverAffectNavigation(false);
	CaptureSphere->SetHiddenInGame(false);
	// The default thin, dim line is near invisible against space after exposure.
	CaptureSphere->ShapeColor = FColor::Orange;
	CaptureSphere->SetLineThickness(5.f);

	// The glow shells are Body's siblings: they carry their own scale, which ApplyGlow() derives
	// from VisualRadius and the glow extent.
	GlowShell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlowShell"));
	GlowShell->SetupAttachment(Root);

	GlowHazeShell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlowHazeShell"));
	GlowHazeShell->SetupAttachment(Root);

	// Only the star shows a haze; a planet opts in by enabling it on the actor or its preset.
	GlowHaze.bEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMeshFinder(PlanetActorPrivate::BodyMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlanetMaterialFinder(
		PlanetActorPrivate::PlanetMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StarMaterialFinder(
		PlanetActorPrivate::StarMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterialFinder(
		PlanetActorPrivate::GlowMaterialPath);
	static ConstructorHelpers::FObjectFinder<UPlanetCaptureSettings> CaptureSettingsFinder(
		PlanetActorPrivate::CaptureSettingsPath);
	CaptureSettings = CaptureSettingsFinder.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ImpulseMaterialFinder(
		PlanetActorPrivate::ImpulseMaterialPath);
	ImpulseShell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImpulseShell"));
	ImpulseShell->SetupAttachment(Root);
	ImpulseShell->SetStaticMesh(BodyMeshFinder.Object);
	ImpulseShell->SetMaterial(0, ImpulseMaterialFinder.Object);
	ImpulseShell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImpulseShell->SetGenerateOverlapEvents(false);
	ImpulseShell->SetCanEverAffectNavigation(false);
	ImpulseShell->SetCastShadow(false);
	ImpulseShell->SetVisibility(false);

	BodyMesh = BodyMeshFinder.Object;
	PlanetMaterial = PlanetMaterialFinder.Object;
	StarMaterial = StarMaterialFinder.Object;
	GlowMaterial = GlowMaterialFinder.Object;

	if (!BodyMeshFinder.Object)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; bodies will render without a mesh."),
			PlanetActorPrivate::BodyMeshPath);
	}
	if (!PlanetMaterial)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; planets keep their mesh material."),
			PlanetActorPrivate::PlanetMaterialPath);
	}
	if (!StarMaterial)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; the star keeps its mesh material."),
			PlanetActorPrivate::StarMaterialPath);
	}
	if (!GlowMaterial)
	{
		UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; the glow shells stay hidden."),
			PlanetActorPrivate::GlowMaterialPath);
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

	RevolvedSeconds = 0.0;

	// The colour instance is transient, so the appearance is rebuilt here as well as the placement.
	SyncParentToOrbit();
	RefreshDerived();
}

void APlanetActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bConstrainToOrbit || !Orbit || OrbitalSpeedDegreesPerSecond == 0.f)
	{
		return;
	}

	// The revolution drives the transform only: the authored angle is read every frame and never
	// advanced, so a stop, a save or a preset write never inherits a running clock.
	RevolvedSeconds += DeltaSeconds;
	SetActorLocation(Orbit->GetPointAtAngle(CurrentOrbitAngleDegrees()));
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

float APlanetActor::CurrentOrbitAngleDegrees() const
{
	return OrbitAngleDegrees + OrbitalSpeedDegreesPerSecond * static_cast<float>(RevolvedSeconds);
}

void APlanetActor::UpdatePlacement()
{
	// The orbit supplies the centre, the radius and the plane; the planet owns the angle.
	if (Orbit)
	{
		SetActorLocation(Orbit->GetPointAtAngle(CurrentOrbitAngleDegrees()));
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
		// parent is dropped: the body returns to the system actor, which is the frame the relative
		// zero of the constrained placement resolves against, so it is never left at the world origin.
		if (const AOrbitActor* OldOrbit = Cast<AOrbitActor>(GetAttachParentActor()))
		{
			AActor* SystemActor = OldOrbit->GetAttachParentActor();
			DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			if (SystemActor)
			{
				AttachToActor(SystemActor, FAttachmentTransformRules::KeepWorldTransform);
			}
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
	SetActorTickEnabled(bConstrainToOrbit && Orbit != nullptr && OrbitalSpeedDegreesPerSecond != 0.f);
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
		if (Body->GetStaticMesh() != BodyMesh)
		{
			Body->SetStaticMesh(BodyMesh);
		}
		Body->SetVisibility(VisualRadius > 0.f);
		Body->SetRelativeScale3D(FVector(UniformScaleForRadius(Body, VisualRadius)));
		ApplyBodyMaterial();
	}

	if (Collider)
	{
		Collider->SetRelativeLocation(FVector::ZeroVector);
		Collider->SetSphereRadius(CollisionRadius);
	}

	// A body that cannot be scaled has no surface for the impulse, and UniformScaleForRadius() already reported it.
	if (ImpulseShell && VisualRadius > 0.f)
	{
		if (BodyMesh && ImpulseShell->GetStaticMesh() != BodyMesh)
		{
			ImpulseShell->SetStaticMesh(BodyMesh);
		}
		ImpulseShell->SetRelativeLocation(FVector::ZeroVector);
		ImpulseShell->SetRelativeScale3D(
			FVector(UniformScaleForRadius(ImpulseShell, VisualRadius * PlanetActorPrivate::ImpulseShellExtent)));
	}

	if (CaptureSphere)
	{
		CaptureSphere->SetRelativeLocation(FVector::ZeroVector);
		CaptureSphere->SetSphereRadius(GetCaptureRadius());
		ApplyCaptureSphereVisibility();
	}

	ApplyGlow();
}

void APlanetActor::ApplyCaptureSphereVisibility()
{
	if (!CaptureSphere)
	{
		return;
	}
	bool bShow = bDrawCaptureSphere;
#if !UE_BUILD_SHIPPING
	bShow |= PlanetActorPrivate::ShowCaptureSphere != 0;
#endif
	CaptureSphere->SetVisibility(bShow && CanCapture());
}

FPlanetCaptureTuning APlanetActor::GetCaptureTuning() const
{
	const UPlanetCaptureSettings* Shared = CaptureSettings ? CaptureSettings.Get() : GetDefault<UPlanetCaptureSettings>();
	return CaptureOverrides.ApplyTo(Shared->Tuning);
}

float APlanetActor::GetCaptureRadius() const
{
	return bIsStar ? 0.f : VisualRadius * GetCaptureTuning().CaptureRadiusScale;
}


void APlanetActor::PlayImpulse(const FVector& HitDirection)
{
	if (!ImpulseShell || !GetWorld())
	{
		return;
	}
	// ponytail: one impulse per planet at a time; a newer hit restarts it. Add custom data slots for overlapping hits.
	const FPlanetCaptureTuning Tuning = GetCaptureTuning();
	ImpulseShell->SetCustomPrimitiveDataVector3(PlanetActorPrivate::ImpulseHitDirectionIndex, HitDirection);
	// The material's Time node reads the world's time, so the start time is on the same clock.
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetActorPrivate::ImpulseStartTimeIndex, GetWorld()->GetTimeSeconds());
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetActorPrivate::ImpulseDurationIndex, Tuning.ImpulseDurationS);
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetActorPrivate::ImpulseMaxAngleIndex,
		FMath::DegreesToRadians(Tuning.ImpulseMaxAngleDeg));
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetActorPrivate::ImpulseWidthIndex,
		FMath::DegreesToRadians(Tuning.ImpulseWidthDeg));
	ImpulseShell->SetVisibility(true);

	TWeakObjectPtr<UStaticMeshComponent> Shell = ImpulseShell;
	GetWorldTimerManager().SetTimer(ImpulseHideTimer, FTimerDelegate::CreateWeakLambda(this, [Shell]()
	{
		if (Shell.IsValid())
		{
			Shell->SetVisibility(false);
		}
	}), Tuning.ImpulseDurationS, false);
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

	if (!ColorMaterial || ColorMaterial->Parent != PlanetMaterial)
	{
		ColorMaterial = Body->CreateDynamicMaterialInstance(0, PlanetMaterial);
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
			*GetNameSafe(PlanetMaterial), PlanetActorPrivate::BaseColorParameterName);
	}

	Body->SetMaterial(0, ColorMaterial);
}

void APlanetActor::ApplyGlow()
{
	if (!GlowShell || !GlowHazeShell)
	{
		return;
	}

	// Validation runs before any binding: a shell is never shown with a material this actor does not
	// own, so a missing asset hides the effect instead of leaving the mesh's opaque sphere on screen.
	if (!GlowMaterial)
	{
		GlowShell->SetVisibility(false);
		GlowHazeShell->SetVisibility(false);
		if (!bReportedMissingGlowMaterial)
		{
			bReportedMissingGlowMaterial = true;
			UE_LOG(LogPlanetActor, Warning, TEXT("%s is missing; the glow shells stay hidden."),
				PlanetActorPrivate::GlowMaterialPath);
		}
		return;
	}

	// UniformScaleForRadius() reports a zero radius and returns 1, which would leave the shells at
	// the scale of the previous refresh. Hiding them here keeps a radius that went to zero from
	// leaving a glowing shell behind without a body.
	if (VisualRadius <= 0.f)
	{
		GlowShell->SetVisibility(false);
		GlowHazeShell->SetVisibility(false);
		return;
	}

	const auto ApplyShell = [this](UStaticMeshComponent& Shell, TObjectPtr<UMaterialInstanceDynamic>& ShellMaterial,
		const FGlowPreset& Data)
	{
		// A shell reuses Body's mesh, so a body mesh changed on the class or a subclass is followed
		// here before the shell is scaled from its bounds.
		if (BodyMesh && Shell.GetStaticMesh() != BodyMesh)
		{
			PlanetActorPrivate::ConfigureGlowShell(Shell, BodyMesh);
		}

		if (!Data.bEnabled || Data.Extent <= 0.f)
		{
			Shell.SetVisibility(false);
			return;
		}

		// The material slot belongs to code. CreateDynamicMaterialInstance() overwrites the slot with
		// its parent argument first and returns a new instance every time, so it runs only when the
		// instance is missing or its parent changed; otherwise the slot is rebound to the instance
		// this actor already owns.
		if (!ShellMaterial || ShellMaterial->Parent != GlowMaterial)
		{
			ShellMaterial = Shell.CreateDynamicMaterialInstance(0, GlowMaterial);
			if (ShellMaterial)
			{
				// The instance is transient, so the editor-time material stays out of the level
				// package and BeginPlay rebuilds it.
				ShellMaterial->SetFlags(RF_Transient);
			}
		}
		else if (Shell.GetMaterial(0) != ShellMaterial)
		{
			Shell.SetMaterial(0, ShellMaterial);
		}

		if (!ShellMaterial)
		{
			Shell.SetVisibility(false);
			if (!bReportedMissingGlowMaterial)
			{
				bReportedMissingGlowMaterial = true;
				UE_LOG(LogPlanetActor, Warning,
					TEXT("%s cannot build a glow instance; the glow shells stay hidden."),
					*GetNameSafe(GlowMaterial));
			}
			return;
		}

		Shell.SetRelativeLocation(FVector::ZeroVector);
		Shell.SetRelativeScale3D(FVector(UniformScaleForRadius(&Shell, VisualRadius * Data.Extent)));

		ShellMaterial->SetVectorParameterValue(PlanetActorPrivate::GlowColorParameterName,
			Data.bTintFromBodyColor ? Color : Data.Color);
		ShellMaterial->SetScalarParameterValue(PlanetActorPrivate::GlowIntensityParameterName, Data.Intensity);
		ShellMaterial->SetScalarParameterValue(PlanetActorPrivate::GlowPowerParameterName, Data.Power);
		ShellMaterial->SetScalarParameterValue(PlanetActorPrivate::GlowInnerRatioParameterName, Data.InnerRatio);
		ShellMaterial->SetScalarParameterValue(PlanetActorPrivate::FadeStrengthParameterName, Data.FadeStrength);

		// Visibility is written last, so a shell is never shown at a stale scale or with the
		// parameters of the previous data.
		Shell.SetVisibility(true);
	};

	ApplyShell(*GlowShell, GlowShellMaterial, Glow);
	ApplyShell(*GlowHazeShell, GlowHazeMaterial, GlowHaze);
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

	// The restored reference owns the parent too, otherwise a stale orbit keeps carrying the body.
	// The sync runs first so the refresh places the body under the parent undo just restored.
	SyncParentToOrbit();
	RefreshDerived();
}
#endif
