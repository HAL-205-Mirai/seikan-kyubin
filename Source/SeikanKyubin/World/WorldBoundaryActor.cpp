#include "World/WorldBoundaryActor.h"

#include "Components/SceneComponent.h"
#include "EngineUtils.h"

AWorldBoundaryActor::AWorldBoundaryActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AWorldBoundaryActor* AWorldBoundaryActor::FindSingle(UWorld& World, const TCHAR*& OutError)
{
	OutError = nullptr;
	AWorldBoundaryActor* Found = nullptr;
	for (AWorldBoundaryActor* Boundary : TActorRange<AWorldBoundaryActor>(&World))
	{
		if (Found)
		{
			OutError = TEXT("multiple world boundary actors; world boundary ownership is ambiguous");
			return nullptr;
		}
		Found = Boundary;
	}
	if (Found && !Found->GetActorScale3D().Equals(FVector::OneVector, KINDA_SMALL_NUMBER))
	{
		OutError = TEXT("scaled world boundary actor is unsupported by the world boundary");
		return nullptr;
	}
	return Found;
}

WorldBoundaryMath::FBoundary AWorldBoundaryActor::GetBoundary() const
{
	WorldBoundaryMath::FBoundary Boundary;
	Boundary.Shape = Shape == EWorldBoundaryShape::Box ? WorldBoundaryMath::EShape::Box : WorldBoundaryMath::EShape::Sphere;
	Boundary.Centre = GetActorLocation();
	Boundary.Rotation = GetActorQuat();
	Boundary.Extent = ExtentCm;
	return Boundary;
}
