#include "Cargo/CargoActor.h"

#include "Cargo/CargoDefinition.h"
#include "Components/StaticMeshComponent.h"

ACargoActor::ACargoActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);

	GetDefault<UCargoDefinition>()->ApplyTo(*Mesh);
}

void ACargoActor::SetDefinition(const UCargoDefinition* NewDefinition, const float SizeScale)
{
	Definition = NewDefinition;
	(Definition ? Definition.Get() : GetDefault<UCargoDefinition>())->ApplyTo(*Mesh, SizeScale);
}

void ACargoActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float SpinDegS = (Definition ? Definition.Get() : GetDefault<UCargoDefinition>())->SelfSpinDegS;
	Mesh->AddLocalRotation(FRotator(0.f, SpinDegS * DeltaSeconds, 0.f));
}
