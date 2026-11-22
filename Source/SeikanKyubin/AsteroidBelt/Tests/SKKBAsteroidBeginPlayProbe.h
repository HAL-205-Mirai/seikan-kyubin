#pragma once

#include "AsteroidBelt/SKKBAsteroid.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "SKKBAsteroidBeginPlayProbe.generated.h"

/** Captures the rock's setup at the point a Blueprint subclass would see BeginPlay. */
UCLASS(NotPlaceable, HideDropdown, Transient)
class ASKKBAsteroidBeginPlayProbe : public ASKKBAsteroid
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override
	{
		Super::BeginPlay();
		LocationAtBegin = GetActorLocation();
		RadiusAtBegin = Collider->GetUnscaledSphereRadius();
		MeshAtBegin = Mesh->GetStaticMesh();
	}
	FVector LocationAtBegin = FVector::ZeroVector;
	float RadiusAtBegin = 0.f;
	TWeakObjectPtr<UStaticMesh> MeshAtBegin;
};
