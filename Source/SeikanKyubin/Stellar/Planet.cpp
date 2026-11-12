#include "Stellar/Planet.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogStellarPlanet, Log, All);

namespace PlanetPrivate
{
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

	/** Custom primitive data slot the planet surface materials read as the pole axis, in mesh space. */
	constexpr int32 SurfacePoleAxisIndex = 0;

	/** Custom primitive data slot the atmosphere materials read as the body radius, in world units. */
	constexpr int32 AtmosphereBodyRadiusIndex = 0;

	/** Custom primitive data slots MF_SunDir reads, on the surface and on the atmosphere shell alike. */
	constexpr int32 SunDirectionIndex = 4;
	constexpr int32 SunIlluminanceIndex = 8;

#if !UE_BUILD_SHIPPING
	// Planets rarely tick, so the change callback, not a per-frame read, applies the new value.
	int32 ShowCaptureSphere = 0;
	FAutoConsoleVariableRef CVarShowCaptureSphere(
		TEXT("skkb.Stellar.ShowCaptureSphere"), ShowCaptureSphere,
		TEXT("1: draws every planet's cargo capture sphere in play."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable*)
		{
			for (TObjectIterator<APlanet> It; It; ++It)
			{
				It->ApplyCaptureSphereVisibility();
			}
		}));
#endif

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

	CaptureSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CaptureSphere"));
	CaptureSphere->SetupAttachment(Root);
	CaptureSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CaptureSphere->SetGenerateOverlapEvents(false);
	CaptureSphere->SetCanEverAffectNavigation(false);
	CaptureSphere->SetHiddenInGame(false);
	// The default thin, dim line is near invisible against space after exposure.
	CaptureSphere->ShapeColor = FColor::Orange;
	CaptureSphere->SetLineThickness(5.f);

	static ConstructorHelpers::FObjectFinder<UPlanetCaptureSettings> CaptureSettingsFinder(PlanetPrivate::CaptureSettingsPath);
	CaptureSettings = CaptureSettingsFinder.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ImpulseMaterialFinder(PlanetPrivate::ImpulseMaterialPath);
	ImpulseShell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImpulseShell"));
	ImpulseShell->SetupAttachment(Root);
	ImpulseShell->SetMaterial(0, ImpulseMaterialFinder.Object);
	ImpulseShell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImpulseShell->SetGenerateOverlapEvents(false);
	ImpulseShell->SetCanEverAffectNavigation(false);
	ImpulseShell->SetCastShadow(false);
	ImpulseShell->SetVisibility(false);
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
	Stars = Params.Stars;
	bInitializedFromSystem = true;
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

FPlanetCaptureTuning APlanet::GetCaptureTuning() const
{
	const UPlanetCaptureSettings* Shared = CaptureSettings ? CaptureSettings.Get() : GetDefault<UPlanetCaptureSettings>();
	return CaptureOverrides.ApplyTo(Shared->Tuning);
}

float APlanet::GetCaptureRadius() const
{
	return GetBodyRadiusCm() * GetCaptureTuning().CaptureRadiusScale;
}

void APlanet::ApplyCaptureSphereVisibility()
{
	bool bShow = bDrawCaptureSphere;
#if !UE_BUILD_SHIPPING
	bShow |= PlanetPrivate::ShowCaptureSphere != 0;
#endif
	CaptureSphere->SetVisibility(bShow && CanCapture());
}

void APlanet::PlayImpulse(const FVector& HitDirection)
{
	if (!GetWorld())
	{
		return;
	}
	// ponytail: one impulse per planet at a time; a newer hit restarts it. Add custom data slots for overlapping hits.
	const FPlanetCaptureTuning Tuning = GetCaptureTuning();
	ImpulseShell->SetCustomPrimitiveDataVector3(PlanetPrivate::ImpulseHitDirectionIndex, HitDirection);
	// The material's Time node reads the world's time, so the start time is on the same clock.
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetPrivate::ImpulseStartTimeIndex, GetWorld()->GetTimeSeconds());
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetPrivate::ImpulseDurationIndex, Tuning.ImpulseDurationS);
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetPrivate::ImpulseMaxAngleIndex, FMath::DegreesToRadians(Tuning.ImpulseMaxAngleDeg));
	ImpulseShell->SetCustomPrimitiveDataFloat(PlanetPrivate::ImpulseWidthIndex, FMath::DegreesToRadians(Tuning.ImpulseWidthDeg));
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

TArray<FPropertyTextFName> APlanet::GetVisualIdOptions() const
{
	return VisualDefinition ? VisualDefinition->GetVisualIdOptions() : TArray<FPropertyTextFName>();
}

void APlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisualDefinition();
	ApplySurfacePoleAxis();
	ApplyScaleAndCollision();
	PlaceAtInitialPhase();
	ApplySunLight();
	if (bInitializedFromSystem)
	{
		OnInitializedFromSystem();
	}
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
		ApplySunLight();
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
	DestroyAtmosphere();
	PrimaryMesh->SetStaticMesh(nullptr);
	PrimaryMesh->EmptyOverrideMaterials();
	if (!VisualDefinition)
	{
		return;
	}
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
	ApplyAtmosphere(Visual->Atmosphere, Mesh);
}

void APlanet::ApplySurfacePoleAxis()
{
	// The mesh spins around SpinAxis under RotationPivot, so the axis is constant in mesh space.
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SurfacePoleAxisIndex,
		SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
}

void APlanet::ApplySunLight()
{
	const FPlanetSunLight Sun = StarLightMath::CombinedSunLight(GetActorLocation(), Stars);
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunDirectionIndex, Sun.Direction);
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunIlluminanceIndex, Sun.Illuminance);
	if (AtmosphereShell)
	{
		AtmosphereShell->SetCustomPrimitiveDataVector3(PlanetPrivate::SunDirectionIndex, Sun.Direction);
		AtmosphereShell->SetCustomPrimitiveDataVector3(PlanetPrivate::SunIlluminanceIndex, Sun.Illuminance);
	}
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

void APlanet::ApplyAtmosphere(const FPlanetAtmosphere& Atmosphere, UStaticMesh* BodyMesh)
{
	UMaterialInterface* Material = Atmosphere.Material.LoadSynchronous();
	if (!Material || !BodyMesh)
	{
		return;
	}
	AtmosphereShell = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	AtmosphereShell->SetupAttachment(Root);
	AtmosphereShell->SetStaticMesh(BodyMesh);
	AtmosphereShell->SetMaterial(0, Material);
	AtmosphereShell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AtmosphereShell->SetGenerateOverlapEvents(false);
	AtmosphereShell->SetCanEverAffectNavigation(false);
	AtmosphereShell->SetCastShadow(false);
	// Back faces stay on screen when the camera is inside the shell; the material ignores the depth test.
	AtmosphereShell->SetReverseCulling(true);
	AtmosphereShellExtent = Atmosphere.ShellExtent;
	if (Root->IsRegistered())
	{
		AtmosphereShell->RegisterComponent();
	}
}

void APlanet::DestroyAtmosphere()
{
	if (IsValid(AtmosphereShell))
	{
		AtmosphereShell->DestroyComponent();
	}
	AtmosphereShell = nullptr;
}

void APlanet::ApplyScaleAndCollision()
{
	SetActorScale3D(FVector::OneVector);
	PlanetPrivate::FitCentered(*PrimaryMesh, Scale);
	if (GlowMesh)
	{
		PlanetPrivate::FitCentered(*GlowMesh, Scale * GlowExtent);
	}
	if (AtmosphereShell)
	{
		PlanetPrivate::FitCentered(*AtmosphereShell, Scale * AtmosphereShellExtent);
		AtmosphereShell->SetCustomPrimitiveDataFloat(PlanetPrivate::AtmosphereBodyRadiusIndex, GetBodyRadiusCm());
	}
	Collision->SetRelativeScale3D(FVector::OneVector);
	Collision->SetSphereRadius(GetCollisionRadiusCm());
	// The material's mask assumes the shell's mesh is the body's own.
	if (UStaticMesh* BodyMesh = PrimaryMesh->GetStaticMesh(); ImpulseShell->GetStaticMesh() != BodyMesh)
	{
		ImpulseShell->SetStaticMesh(BodyMesh);
	}
	PlanetPrivate::FitCentered(*ImpulseShell, Scale * PlanetPrivate::ImpulseShellExtent);
	CaptureSphere->SetSphereRadius(GetCaptureRadius());
	ApplyCaptureSphereVisibility();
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
