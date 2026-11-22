#include "AsteroidBelt/SKKBAsteroid.h"

#include "Breakable/SKKBBreakableComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Score/SKKBScoreComponent.h"

FTransform SKKBAsteroidMeshTransform(const FBoxSphereBounds& MeshBounds, const float RadiusCm)
{
	const double Scale = MeshBounds.SphereRadius > UE_KINDA_SMALL_NUMBER
		? double(RadiusCm) / MeshBounds.SphereRadius
		: 1.0;
	return FTransform(FQuat::Identity, -MeshBounds.Origin * Scale, FVector(Scale));
}

ASKKBAsteroid::ASKKBAsteroid()
{
	PrimaryActorTick.bCanEverTick = false;

	Collider = CreateDefaultSubobject<USphereComponent>(TEXT("Collider"));
	SetRootComponent(Collider);
	// Configured here as well as in the breakable's BeginPlay, so a rock is never a blocking body before play.
	USKKBBreakableComponent::ConfigureCollider(*Collider);

	SpinPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SpinPivot"));
	SpinPivot->SetupAttachment(Collider);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SpinPivot);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);

	Breakable = CreateDefaultSubobject<USKKBBreakableComponent>(TEXT("Breakable"));
	Breakable->FadeSeconds = 0.f;
	// The sphere, never the mesh: a rock's mesh is its largest part and would win the automatic pick.
	Breakable->Collider.ComponentProperty = GET_MEMBER_NAME_CHECKED(ASKKBAsteroid, Collider);

	// The score treats a tagged body as a near-miss target; a broken rock is skipped through its breakable.
	Tags.Add(SKKBScoreTags::NearMissTarget);
}

void ASKKBAsteroid::SetRock(const FSKKBRockLook& Look, const float RadiusCm, const FQuat& Rotation,
	const FVector& SpinAxis, const float SpinRadS)
{
	Collider->SetSphereRadius(RadiusCm);
	Mesh->SetStaticMesh(Look.Mesh);
	Mesh->SetRelativeTransform(Look.Mesh
		? SKKBAsteroidMeshTransform(Look.Mesh->GetBounds(), RadiusCm)
		: FTransform::Identity);
	if (Look.Material)
	{
		Mesh->SetMaterial(0, Look.Material);
	}
	if (Breakable)
	{
		Breakable->BurstColor = Look.BurstColor;
	}
	SpinPivot->SetRelativeRotation(Rotation);
	SpinAxisLocal = SpinAxis.GetSafeNormal();
	SpinSpeedRadS = SpinRadS;
}

void ASKKBAsteroid::AdvanceSpin(const float DeltaSeconds)
{
	if (Breakable && Breakable->IsBroken())
	{
		return;
	}
	if (SpinPivot && !FMath::IsNearlyZero(SpinSpeedRadS))
	{
		SpinPivot->AddLocalRotation(FQuat(SpinAxisLocal, SpinSpeedRadS * DeltaSeconds));
	}
}
