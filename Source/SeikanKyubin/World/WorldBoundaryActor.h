#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/WorldBoundaryMath.h"
#include "WorldBoundaryActor.generated.h"

UENUM(BlueprintType)
enum class EWorldBoundaryShape : uint8
{
	Sphere,
	Box
};

/** The level's play area: centred on this actor and turned with it. A level holds at most one. */
UCLASS()
class SEIKANKYUBIN_API AWorldBoundaryActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldBoundaryActor();

	/** The sphere's radius, or the box's half size, in cm. */
	UPROPERTY(EditAnywhere, Category="Boundary", meta=(ClampMin="1")) float ExtentCm = 26000.f;
	UPROPERTY(EditAnywhere, Category="Boundary") EWorldBoundaryShape Shape = EWorldBoundaryShape::Sphere;

	/** The level's one boundary actor; null when there is none, and null with OutError when there are several or it is scaled. */
	static AWorldBoundaryActor* FindSingle(UWorld& World, const TCHAR*& OutError);

	WorldBoundaryMath::FBoundary GetBoundary() const;
};
