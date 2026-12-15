#include "Stellar/Planet.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarCollision.h"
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

	/** Custom primitive data slots MF_SunDir reads, on the surface, the atmosphere shell and the ring alike. */
	constexpr int32 SunDirectionIndex = 4;
	constexpr int32 SunIlluminanceIndex = 8;

	/** The ring is a flat cylinder the material marches through and cuts to its two radii, so it needs no mesh of its own. */
	const TCHAR* const RingMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** Custom primitive data slots of the ring: the body radius and thickness on the ring, the radii on the ring and on the surface. */
	constexpr int32 RingBodyRadiusIndex = 0;
	constexpr int32 RingInnerRadiusIndex = 12;
	constexpr int32 RingOuterRadiusIndex = 13;
	constexpr int32 RingThicknessIndex = 14;

	/** Orbit lines use the ring's flat cylinder; the material finds the line where the view ray passes nearest to it. */
	constexpr double OrbitLineCarrierMargin = 1.15; // carrier radius over the line radius: room for the line width
	constexpr float OrbitLineCarrierHalfThickness = 0.02f; // over the body radius

	/** Custom primitive data slots of an orbit line. */
	constexpr int32 OrbitLineBodyRadiusIndex = 0;
	constexpr int32 OrbitLineRadiusIndex = 1;
	constexpr int32 OrbitLineHalfThicknessIndex = 2;

	/** Custom primitive data slot the shield material reads as the pole axis, like the surface. */
	constexpr int32 ShieldPoleAxisIndex = 0;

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
	Collision->SetCollisionProfileName(StellarCollision::ProfileName);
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

	CargoReceiver = CreateDefaultSubobject<UCargoReceiverComponent>(TEXT("CargoReceiver"));
	CargoReceiver->SetupAttachment(Root);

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
	if (!Params.VisualId.IsNone())
	{
		VisualId = Params.VisualId;
	}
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

TOptional<float> APlanet::GetBaseRadiusCmFromClass(TSubclassOf<APlanet> PlanetClass, FName VisualId)
{
	const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr;
	return Defaults && Defaults->VisualDefinition
		? Defaults->VisualDefinition->LoadBodyRadiusCm(VisualId.IsNone() ? Defaults->VisualId : VisualId) : TOptional<float>();
}

bool APlanet::ClassHasVisual(TSubclassOf<APlanet> PlanetClass, FName VisualId)
{
	const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr;
	return Defaults && Defaults->VisualDefinition && Defaults->VisualDefinition->FindVisual(VisualId);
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

void APlanet::StopImpulse()
{
	ImpulseShell->SetVisibility(false);
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ImpulseHideTimer);
	}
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
	CargoReceiver->OnCargoReceived.AddUObject(this, &APlanet::PlayImpulse);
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
	ApplySunLight();
	RotationPivot->SetRelativeRotation(StellarOrbitMath::SpinAt(SpinAxis, SpinSpeedDegS * TimeScale, ElapsedS));
}

bool APlanet::HasMotion() const
{
	const bool bSunMoves = Stars.ContainsByPredicate([](const AStar* Star) { return Star && Star->HasMotion(); });
	return bSunMoves || (TimeScale != 0.f && (OrbitalSpeedDegS != 0.f || SpinSpeedDegS != 0.f));
}

void APlanet::ApplyVisualDefinition()
{
	DestroyGlow();
	DestroyAtmosphere();
	DestroyRing();
	DestroyOrbitLines();
	DestroyShield();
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
	ApplyShield(Visual->Shield, Mesh);
	if (Mesh)
	{
		ApplyRing(Visual->Ring);
		ApplyOrbitLines(Visual->OrbitLines);
	}
}

void APlanet::ApplySurfacePoleAxis()
{
	// The mesh spins around SpinAxis under RotationPivot, so the axis is constant in mesh space.
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SurfacePoleAxisIndex,
		SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
}

void APlanet::ApplySunLight()
{
	TArray<FStarLightSource, TInlineAllocator<4>> Sources;
	for (const AStar* Star : Stars)
	{
		if (Star) Sources.Add(Star->GetLightSource());
	}
	const FPlanetSunLight Sun = StarLightMath::CombinedSunLight(GetActorLocation(), Sources);
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunDirectionIndex, Sun.Direction);
	PrimaryMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunIlluminanceIndex, Sun.Illuminance);
	if (AtmosphereShell)
	{
		AtmosphereShell->SetCustomPrimitiveDataVector3(PlanetPrivate::SunDirectionIndex, Sun.Direction);
		AtmosphereShell->SetCustomPrimitiveDataVector3(PlanetPrivate::SunIlluminanceIndex, Sun.Illuminance);
	}
	if (RingMesh)
	{
		RingMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunDirectionIndex, Sun.Direction);
		RingMesh->SetCustomPrimitiveDataVector3(PlanetPrivate::SunIlluminanceIndex, Sun.Illuminance);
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

void APlanet::ApplyRing(const FPlanetRing& Ring)
{
	UMaterialInterface* Material = Ring.Material.LoadSynchronous();
	if (!Material || Ring.OuterRadius <= Ring.InnerRadius)
	{
		return;
	}
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, PlanetPrivate::RingMeshPath);
	if (!Cylinder)
	{
		UE_LOG(LogStellarPlanet, Error, TEXT("%s cannot load %s; the ring is not drawn."), *GetName(), PlanetPrivate::RingMeshPath);
		return;
	}
	RingMesh = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	RingMesh->SetupAttachment(Root);
	RingMesh->SetStaticMesh(Cylinder);
	RingMesh->SetMaterial(0, Material);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMesh->SetGenerateOverlapEvents(false);
	RingMesh->SetCanEverAffectNavigation(false);
	RingMesh->SetCastShadow(false);
	// Back faces stay on screen when the camera is inside the ring; the material ignores the depth test.
	RingMesh->SetReverseCulling(true);
	// The ring and the atmosphere shell share one centre; a small offset sorts the ring over the shell's glow
	// without the global reach of a sort priority, which would also draw it over trails and coronas in front.
	RingMesh->SetTranslucencySortDistanceOffset(-1.f);
	RingInnerRadius = Ring.InnerRadius;
	RingOuterRadius = Ring.OuterRadius;
	RingThickness = Ring.Thickness;
	if (Root->IsRegistered())
	{
		RingMesh->RegisterComponent();
	}
}

void APlanet::DestroyRing()
{
	if (IsValid(RingMesh))
	{
		RingMesh->DestroyComponent();
	}
	RingMesh = nullptr;
	RingInnerRadius = 0.f;
	RingOuterRadius = 0.f;
	RingThickness = 0.f;
}

UStaticMeshComponent* APlanet::CreateUnspunOverlay(UStaticMesh* Mesh, UMaterialInterface* Material)
{
	UStaticMeshComponent* Overlay = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Overlay->SetupAttachment(Root);
	Overlay->SetStaticMesh(Mesh);
	Overlay->SetMaterial(0, Material);
	Overlay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Overlay->SetGenerateOverlapEvents(false);
	Overlay->SetCanEverAffectNavigation(false);
	Overlay->SetCastShadow(false);
	if (Root->IsRegistered())
	{
		Overlay->RegisterComponent();
	}
	return Overlay;
}

void APlanet::ApplyOrbitLines(const TArray<FPlanetOrbitLine>& Lines)
{
	UStaticMesh* Cylinder = nullptr;
	for (const FPlanetOrbitLine& Line : Lines)
	{
		UMaterialInterface* Material = Line.Material.LoadSynchronous();
		if (!Material)
		{
			continue;
		}
		Cylinder = Cylinder ? Cylinder : LoadObject<UStaticMesh>(nullptr, PlanetPrivate::RingMeshPath);
		if (!Cylinder)
		{
			UE_LOG(LogStellarPlanet, Error, TEXT("%s cannot load %s; the orbit lines are not drawn."), *GetName(), PlanetPrivate::RingMeshPath);
			return;
		}
		OrbitLineMeshes.Add(CreateUnspunOverlay(Cylinder, Material));
		OrbitLineShapes.Add(Line);
	}
}

void APlanet::DestroyOrbitLines()
{
	for (UStaticMeshComponent* Line : OrbitLineMeshes)
	{
		if (IsValid(Line))
		{
			Line->DestroyComponent();
		}
	}
	OrbitLineMeshes.Reset();
	OrbitLineShapes.Reset();
}

void APlanet::ApplyShield(const FPlanetShield& Shield, UStaticMesh* BodyMesh)
{
	UMaterialInterface* Material = Shield.Material.LoadSynchronous();
	if (!Material || !BodyMesh)
	{
		return;
	}
	ShieldShell = CreateUnspunOverlay(BodyMesh, Material);
	ShieldExtent = Shield.Radius;
}

void APlanet::DestroyShield()
{
	if (IsValid(ShieldShell))
	{
		ShieldShell->DestroyComponent();
	}
	ShieldShell = nullptr;
}

void APlanet::ApplyOrbitLineShapes()
{
	const FVector UnitSpinAxis = SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FQuat EquatorFrame = FQuat::FindBetweenNormals(FVector::UpVector, UnitSpinAxis);
	for (int32 Index = 0; Index < OrbitLineMeshes.Num(); ++Index)
	{
		UStaticMeshComponent& Mesh = *OrbitLineMeshes[Index];
		const FPlanetOrbitLine& Line = OrbitLineShapes[Index];
		const FVector CylinderExtent = Mesh.GetStaticMesh()->GetBounds().BoxExtent;
		const double AcrossScale = GetBodyRadiusCm() * Line.Radius * PlanetPrivate::OrbitLineCarrierMargin / CylinderExtent.X;
		const double AlongAxisScale = GetBodyRadiusCm() * PlanetPrivate::OrbitLineCarrierHalfThickness / CylinderExtent.Z;
		Mesh.SetRelativeScale3D(FVector(AcrossScale, AcrossScale, AlongAxisScale));
		Mesh.SetRelativeRotation(EquatorFrame
			* FQuat(FVector::UpVector, FMath::DegreesToRadians(Line.YawDeg))
			* FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Line.InclinationDeg)));
		Mesh.SetCustomPrimitiveDataFloat(PlanetPrivate::OrbitLineBodyRadiusIndex, GetBodyRadiusCm());
		Mesh.SetCustomPrimitiveDataFloat(PlanetPrivate::OrbitLineRadiusIndex, Line.Radius);
		Mesh.SetCustomPrimitiveDataFloat(PlanetPrivate::OrbitLineHalfThicknessIndex, PlanetPrivate::OrbitLineCarrierHalfThickness);
	}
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
	PrimaryMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingInnerRadiusIndex, RingInnerRadius);
	PrimaryMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingOuterRadiusIndex, RingOuterRadius);
	if (RingMesh)
	{
		const UStaticMesh* Cylinder = RingMesh->GetStaticMesh();
		const FVector CylinderExtent = Cylinder ? Cylinder->GetBounds().BoxExtent : FVector::OneVector;
		const double AcrossScale = GetBodyRadiusCm() * RingOuterRadius / CylinderExtent.X;
		const double AlongAxisScale = GetBodyRadiusCm() * RingThickness * 0.5 / CylinderExtent.Z;
		RingMesh->SetRelativeScale3D(FVector(AcrossScale, AcrossScale, AlongAxisScale));
		RingMesh->SetRelativeRotation(FQuat::FindBetweenNormals(
			FVector::UpVector, SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)));
		RingMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingBodyRadiusIndex, GetBodyRadiusCm());
		RingMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingInnerRadiusIndex, RingInnerRadius);
		RingMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingOuterRadiusIndex, RingOuterRadius);
		RingMesh->SetCustomPrimitiveDataFloat(PlanetPrivate::RingThicknessIndex, RingThickness);
	}
	ApplyOrbitLineShapes();
	if (ShieldShell)
	{
		PlanetPrivate::FitCentered(*ShieldShell, Scale * ShieldExtent);
		ShieldShell->SetCustomPrimitiveDataVector3(PlanetPrivate::ShieldPoleAxisIndex,
			SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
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
