#include "Cargo/CargoActor.h"

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoField.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoActor, Log, All);

namespace CargoActorPrivate
{
	constexpr int32 GlowFadeDataIndex = 0;
}

ACargoActor::ACargoActor()
{
	PrimaryActorTick.bCanEverTick = true;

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

void ACargoActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == ECargoState::Flying
		&& PhysicsRoot->GetPhysicsLinearVelocity().Size() < GetDefinitionOrDefault().SettleSpeedCmS)
	{
		Settle();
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
