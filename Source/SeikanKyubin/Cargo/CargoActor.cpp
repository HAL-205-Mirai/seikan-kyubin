#include "Cargo/CargoActor.h"

#include "Cargo/CargoDefinition.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"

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

	GetDefault<UCargoDefinition>()->ApplyTo(*Mesh);
}

void ACargoActor::SetDefinition(const UCargoDefinition* NewDefinition, const float SizeScale)
{
	Definition = NewDefinition;
	GetDefinitionOrDefault().ApplyTo(*Mesh, SizeScale);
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

void ACargoActor::StartFloating(const FCargoOrbit& NewOrbit, const FCargoSpin& NewSpin)
{
	Orbit = NewOrbit;
	Spin = NewSpin;
	State = ECargoState::Floating;
	SetActorLocation(Orbit.GetPoint());
	Mesh->SetRelativeRotation(Spin.GetRotation());
}

void ACargoActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State != ECargoState::Floating)
	{
		Mesh->AddLocalRotation(FRotator(0.f, GetDefinitionOrDefault().SelfSpinDegS * DeltaSeconds, 0.f));
		return;
	}
	Orbit.AngleRad = FMath::Fmod(Orbit.AngleRad + Orbit.AngularSpeedRadS * DeltaSeconds, UE_TWO_PI);
	SetActorLocation(Orbit.GetPoint());
	Spin.Advance(DeltaSeconds);
	Mesh->SetRelativeRotation(Spin.GetRotation());
}
