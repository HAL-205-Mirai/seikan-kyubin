#include "Cargo/CargoActor.h"

#include "Breakable/SKKBBreaking.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoField.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Score/SKKBScoreComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Stellar/Planet.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoActor, Log, All);

namespace CargoActorPrivate
{
	constexpr int32 GlowFadeDataIndex = 0;
}

ACargoActor::ACargoActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// Flying sweeps read the synced physics pose and this frame's pre-physics belt motion.
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	// The body Chaos moves after launch; the mesh spins under it, so the spin never writes into the simulated body.
	PhysicsRoot = CreateDefaultSubobject<USphereComponent>(TEXT("PhysicsRoot"));
	PhysicsRoot->InitSphereRadius(25.f);
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PhysicsRoot->SetGenerateOverlapEvents(false);
	PhysicsRoot->SetCanEverAffectNavigation(false);
	SetRootComponent(PhysicsRoot);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(PhysicsRoot);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterial(TEXT("/Game/Cargo/MI_CargoGlow.MI_CargoGlow"));
	GlowShell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlowShell"));
	GlowShell->SetupAttachment(PhysicsRoot);
	GlowShell->SetStaticMesh(Sphere.Object);
	GlowShell->SetMaterial(0, GlowMaterial.Object);
	GlowShell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlowShell->SetGenerateOverlapEvents(false);
	GlowShell->SetCanEverAffectNavigation(false);
	GlowShell->SetCastShadow(false);
	// Only the far side is drawn: the halo stays with the camera inside the shell and is never added twice.
	GlowShell->SetReverseCulling(true);
	GlowShell->SetVisibility(false);

	GetDefault<UCargoDefinition>()->ApplyTo(*Mesh);
}

void ACargoActor::SetDefinition(const UCargoDefinition* NewDefinition, const float SizeScale)
{
	Definition = NewDefinition;
	GetDefinitionOrDefault().ApplyTo(*Mesh, SizeScale);
}

void ACargoActor::FitGlowShell()
{
	const UStaticMesh* CargoMesh = Mesh->GetStaticMesh();
	const UStaticMesh* ShellMesh = GlowShell->GetStaticMesh();
	if (!CargoMesh || !ShellMesh)
	{
		return;
	}
	const double CargoRadiusCm = CargoMesh->GetBounds().SphereRadius * Mesh->GetRelativeScale3D().GetMax();
	GlowShell->SetRelativeScale3D(FVector(GlowExtent * CargoRadiusCm / ShellMesh->GetBounds().SphereRadius));
}

float ACargoActor::GetGlowFade() const
{
	const double TargetSpeed = FMath::Abs(TargetAngularSpeedRadS);
	return TargetSpeed > UE_KINDA_SMALL_NUMBER
		? float(FMath::Clamp(FMath::Abs(Orbit.AngularSpeedRadS) / TargetSpeed, 0.0, 1.0))
		: 1.f;
}

const UCargoDefinition& ACargoActor::GetDefinitionOrDefault() const
{
	return Definition ? *Definition : *GetDefault<UCargoDefinition>();
}

bool ACargoActor::Launch(const FVector& AimPoint, const FVector& ShipVelocity)
{
	const FVector Direction = (AimPoint - GetActorLocation()).GetSafeNormal();
	if (State != ECargoState::Held || Direction.IsZero())
	{
		return false;
	}
	const UCargoDefinition& Numbers = GetDefinitionOrDefault();
	const double Speed = FMath::Max<double>(Numbers.MinimumLaunchSpeed, Numbers.LaunchSpeed + FVector::DotProduct(ShipVelocity, Direction));

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	// Chaos builds no body for NoCollision, so the root takes part in physics only, and blocks or overlaps nothing.
	PhysicsRoot->SetCollisionResponseToAllChannels(ECR_Ignore);
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	PhysicsRoot->SetEnableGravity(false);
	PhysicsRoot->SetLinearDamping(Numbers.LinearDamping);
	PhysicsRoot->SetSimulatePhysics(true);
	PhysicsRoot->SetPhysicsLinearVelocity(Direction * Speed);

	State = ECargoState::Flying;
	LastFlyingLocation = GetActorLocation();
	PlanetsAroundLaunch.Reset();
	for (APlanet* Planet : TActorRange<APlanet>(GetWorld()))
	{
		if (Planet->CanCapture() && FVector::Dist(Planet->GetActorLocation(), LastFlyingLocation) <= Planet->GetCaptureRadius())
		{
			PlanetsAroundLaunch.Add(Planet);
		}
	}
	SetLifeSpan(Numbers.LaunchLifeSpanS);
	return true;
}

void ACargoActor::StartFloating(const FCargoOrbit& NewOrbit, const FCargoSpin& NewSpin,
	const TOptional<double> NewTargetAngularSpeedRadS)
{
	Orbit = NewOrbit;
	Spin = NewSpin;
	TargetAngularSpeedRadS = NewTargetAngularSpeedRadS.Get(Orbit.AngularSpeedRadS);
	State = ECargoState::Floating;
	PhysicsRoot->SetCollisionObjectType(CollisionChannel);
	PhysicsRoot->SetCollisionResponseToAllChannels(ECR_Ignore);
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetActorLocation(Orbit.GetPoint());
	Mesh->SetRelativeRotation(Spin.GetRotation());

	FitGlowShell();
	GlowShell->SetCustomPrimitiveDataFloat(CargoActorPrivate::GlowFadeDataIndex, GetGlowFade());
	GlowShell->SetVisibility(true);
}

void ACargoActor::BeginJoinRing(const FVector& TargetMeshScale, const float DurationS)
{
	State = ECargoState::Held;
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlowShell->SetVisibility(false);
	bJoiningRing = true;
	JoinDurationS = DurationS;
	JoinElapsedS = 0.f;
	JoinFromMeshRotation = Mesh->GetRelativeRotation().Quaternion();
	JoinFromMeshScale = Mesh->GetRelativeScale3D();
	JoinToMeshScale = TargetMeshScale;
}

float ACargoActor::GetJoinAlpha() const
{
	return JoinDurationS > 0.f ? FMath::SmoothStep(0.f, 1.f, JoinElapsedS / JoinDurationS) : 1.f;
}

void ACargoActor::Settle()
{
	const FVector Velocity = PhysicsRoot->GetPhysicsLinearVelocity();
	PhysicsRoot->SetSimulatePhysics(false);
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (ACargoField* Field = ACargoField::FindNearest(GetWorld(), GetActorLocation()))
	{
		Field->AdoptCargo(*this, Velocity);
		return;
	}
	UE_LOG(LogCargoActor, Warning, TEXT("%s: no cargo field to settle in; stays where it stopped."), *GetName());
	FCargoOrbit StayHere;
	StayHere.CentreCm = GetActorLocation();
	StartFloating(StayHere);
}

APlanet* ACargoActor::FindCapturingPlanet() const
{
	// ponytail: walks every planet per flying cargo per tick; planets are few. Cache them in a subsystem if that grows.
	for (APlanet* Planet : TActorRange<APlanet>(GetWorld()))
	{
		const float Radius = PlanetsAroundLaunch.Contains(Planet) ? Planet->GetBodyRadiusCm() : Planet->GetCaptureRadius();
		if (Planet->CanCapture() && FMath::PointDistToSegment(Planet->GetActorLocation(), LastFlyingLocation,
			GetActorLocation()) <= Radius)
		{
			return Planet;
		}
	}
	return nullptr;
}

void ACargoActor::BeginAbsorb(APlanet& Planet)
{
	AbsorbSpeedCmS = PhysicsRoot->GetPhysicsLinearVelocity().Size();
	PhysicsRoot->SetSimulatePhysics(false);
	PhysicsRoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetLifeSpan(0.f);

	State = ECargoState::Absorbed;
	AbsorbingPlanet = &Planet;
	const FVector FromCentre = GetActorLocation() - Planet.GetActorLocation();
	AbsorbFromDistanceCm = FromCentre.Size();
	AbsorbHitDirection = FromCentre.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	AbsorbFromMeshScale = Mesh->GetRelativeScale3D();
}

void ACargoActor::NotifyLauncherOfDelivery() const
{
	const APawn* Launcher = GetInstigator();
	if (USKKBScoreComponent* Score = Launcher ? Launcher->FindComponentByClass<USKKBScoreComponent>() : nullptr)
	{
		Score->NotifyDelivery();
	}
}

void ACargoActor::TickAbsorb(const float DeltaSeconds)
{
	APlanet* Planet = AbsorbingPlanet.Get();
	if (!Planet)
	{
		Destroy();
		return;
	}
	const FPlanetCaptureTuning Tuning = Planet->GetCaptureTuning();
	AbsorbSpeedCmS = FMath::Max(AbsorbSpeedCmS + Tuning.AccelerationCmS2 * DeltaSeconds, double(Tuning.MinimumSpeedCmS));

	// Measured from where the planet is now, so an orbiting planet carries the pull with it.
	const FVector Centre = Planet->GetActorLocation();
	const FVector FromCentre = GetActorLocation() - Centre;
	const double DistanceCm = FMath::Max(FromCentre.Size() - AbsorbSpeedCmS * DeltaSeconds, 0.0);
	SetActorLocation(Centre + FromCentre.GetSafeNormal(UE_SMALL_NUMBER, AbsorbHitDirection) * DistanceCm);

	const double SurfaceCm = Planet->GetBodyRadiusCm();
	const double Progress = FMath::Clamp(
		(AbsorbFromDistanceCm - DistanceCm) / FMath::Max(AbsorbFromDistanceCm - SurfaceCm, 1.0), 0.0, 1.0);
	Mesh->SetRelativeScale3D(FMath::Lerp(AbsorbFromMeshScale, FVector::ZeroVector, Progress));
	SelfSpinDeg = FMath::Fmod(SelfSpinDeg + GetDefinitionOrDefault().SelfSpinDegS * (1.f + 3.f * Progress) * DeltaSeconds, 360.f);
	Mesh->SetRelativeRotation(FRotator(0.f, SelfSpinDeg, 0.f));

	if (DistanceCm <= SurfaceCm)
	{
		Planet->PlayImpulse(AbsorbHitDirection);
		NotifyLauncherOfDelivery();
		Destroy();
	}
}

void ACargoActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == ECargoState::Flying)
	{
		// The rocks this frame's flight crossed break first: a spent cargo dies on them and never reaches a planet.
		if (UWorld* World = GetWorld())
		{
			const int32 Broken = SKKBBreaking::BreakAlong(*World, LastFlyingLocation, GetActorLocation(),
				PhysicsRoot->GetScaledSphereRadius(), *this, PhysicsRoot->GetPhysicsLinearVelocity());
			if (Broken > 0 && bSpentOnBreak)
			{
				Destroy();
				return;
			}
		}
		if (APlanet* Planet = FindCapturingPlanet())
		{
			BeginAbsorb(*Planet);
		}
		else if (PhysicsRoot->GetPhysicsLinearVelocity().Size() < GetDefinitionOrDefault().SettleSpeedCmS)
		{
			Settle();
		}
		LastFlyingLocation = GetActorLocation();
	}
	if (State == ECargoState::Absorbed)
	{
		TickAbsorb(DeltaSeconds);
		return;
	}
	if (State != ECargoState::Floating)
	{
		SelfSpinDeg = FMath::Fmod(SelfSpinDeg + GetDefinitionOrDefault().SelfSpinDegS * DeltaSeconds, 360.f);
		JoinElapsedS = FMath::Min(JoinElapsedS + DeltaSeconds, JoinDurationS);
		const float Alpha = GetJoinAlpha();
		Mesh->SetRelativeRotation(FQuat::Slerp(JoinFromMeshRotation, FRotator(0.f, SelfSpinDeg, 0.f).Quaternion(), Alpha));
		if (bJoiningRing)
		{
			Mesh->SetRelativeScale3D(FMath::Lerp(JoinFromMeshScale, JoinToMeshScale, double(Alpha)));
			bJoiningRing = Alpha < 1.f;
		}
		return;
	}
	const double RampRate = FMath::Abs(TargetAngularSpeedRadS) / GetDefinitionOrDefault().SettleRampS;
	Orbit.AngularSpeedRadS = FMath::FInterpConstantTo(Orbit.AngularSpeedRadS, TargetAngularSpeedRadS, double(DeltaSeconds), RampRate);
	Orbit.AngleRad = FMath::Fmod(Orbit.AngleRad + Orbit.AngularSpeedRadS * DeltaSeconds, UE_TWO_PI);
	GlowShell->SetCustomPrimitiveDataFloat(CargoActorPrivate::GlowFadeDataIndex, GetGlowFade());
	SetActorLocation(Orbit.GetPoint());
	Spin.Advance(DeltaSeconds);
	Mesh->SetRelativeRotation(Spin.GetRotation());
}
