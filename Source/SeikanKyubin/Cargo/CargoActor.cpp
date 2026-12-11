#include "Cargo/CargoActor.h"

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoSunLight.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Score/SKKBScoreComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoActor, Log, All);

ACargoActor::ACargoActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// The root only carries the mesh and the actor's location; nothing simulates or collides.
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

bool ACargoActor::Launch(UCargoReceiverComponent& Receiver)
{
	if (State != ECargoState::Held)
	{
		return false;
	}
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FlyingReceiver = &Receiver;
	LaunchMeshScale = Mesh->GetRelativeScale3D();
	State = ECargoState::Flying;
	return true;
}

void ACargoActor::NotifyLauncherOfDelivery() const
{
	const APawn* Launcher = GetInstigator();
	if (USKKBScoreComponent* Score = Launcher ? Launcher->FindComponentByClass<USKKBScoreComponent>() : nullptr)
	{
		Score->NotifyDelivery();
	}
}

void ACargoActor::ApplyNearSurfaceLook(const float ToSurfaceCm, const float SurfaceRadiusCm, const float DeltaSeconds)
{
	const float ShrinkStartCm = 0.1f * SurfaceRadiusCm;
	const float Progress = ShrinkStartCm > 0.f ? FMath::Clamp(1.f - ToSurfaceCm / ShrinkStartCm, 0.f, 1.f) : 0.f;
	Mesh->SetRelativeScale3D(FMath::Lerp(LaunchMeshScale, FVector::ZeroVector, Progress));
	SelfSpinDeg = FMath::Fmod(SelfSpinDeg + GetDefinitionOrDefault().SelfSpinDegS * (1.f + 3.f * Progress) * DeltaSeconds, 360.f);
	Mesh->SetRelativeRotation(FRotator(0.f, SelfSpinDeg, 0.f));
}

void ACargoActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CargoSunLight::ApplySun(*Mesh, Mesh->GetComponentLocation());
	if (State == ECargoState::Flying)
	{
		UCargoReceiverComponent* Receiver = FlyingReceiver.Get();
		if (!Receiver)
		{
			Destroy();
			return;
		}
		// The direction is read again every tick, so a moving receiver is always reached.
		const FVector FromReceiver = GetActorLocation() - Receiver->GetComponentLocation();
		const double StepCm = GetDefinitionOrDefault().LaunchSpeed * DeltaSeconds;
		const double ToSurfaceCm = FromReceiver.Size() - Receiver->SurfaceRadiusCm;
		if (ToSurfaceCm <= StepCm)
		{
			bArrived = true;
			Receiver->Receive(FromReceiver.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
			NotifyLauncherOfDelivery();
			Destroy();
			return;
		}
		ApplyNearSurfaceLook(static_cast<float>(ToSurfaceCm), Receiver->SurfaceRadiusCm, DeltaSeconds);
		FlightVelocity = -FromReceiver.GetSafeNormal() * GetDefinitionOrDefault().LaunchSpeed;
		SetActorLocation(GetActorLocation() + FlightVelocity * DeltaSeconds);
		return;
	}
	SelfSpinDeg = FMath::Fmod(SelfSpinDeg + GetDefinitionOrDefault().SelfSpinDegS * DeltaSeconds, 360.f);
	Mesh->SetRelativeRotation(FRotator(0.f, SelfSpinDeg, 0.f));
}

void ACargoActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (State == ECargoState::Flying && !bArrived)
	{
		if (UCargoReceiverComponent* Receiver = FlyingReceiver.Get())
		{
			Receiver->Release();
		}
	}
	Super::EndPlay(EndPlayReason);
}
