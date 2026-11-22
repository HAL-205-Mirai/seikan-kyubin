#pragma once

#include "AsteroidBelt/AsteroidBeltLayout.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/BoxSphereBounds.h"
#include "SKKBAsteroid.generated.h"

class USKKBBreakableComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Where a rock's mesh goes inside its actor: the mesh's bounds scaled to RadiusCm and centred on the actor's pivot.
 * The asteroid and the belt's editor preview both use it, so the preview shows exactly what play spawns.
 */
SEIKANKYUBIN_API FTransform SKKBAsteroidMeshTransform(const FBoxSphereBounds& MeshBounds, float RadiusCm);

/**
 * One breakable rock of the belt: a collision sphere, a spinning pivot and the mesh on it. The belt gives it its look
 * and spin once after spawning; it does not tick itself, and a broken rock holds still until Restore.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASKKBAsteroid : public AActor
{
	GENERATED_BODY()

public:
	ASKKBAsteroid();

	/** The rock's collision sphere, and the breakable's collider: its radius is the rock's, its centre the actor's. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asteroid")
	TObjectPtr<USphereComponent> Collider;

	/** Turns the mesh about the rock's spin axis; it starts at the rock's rolled rotation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asteroid")
	TObjectPtr<USceneComponent> SpinPivot;

	/** The rock's mesh, scaled so its bounding sphere is the rock's radius. No collision, no overlap events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asteroid")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** The rock's breakable: a break hides the whole rock until Restore. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asteroid")
	TObjectPtr<USKKBBreakableComponent> Breakable;

	/**
	 * Sizes and dresses the rock: the collision sphere's radius, the mesh and its slot 0 material, the mesh's starting
	 * rotation, and the spin axis and speed. The mesh is scaled through SKKBAsteroidMeshTransform.
	 */
	void SetRock(const FSKKBRockLook& Look, float RadiusCm, const FQuat& Rotation, const FVector& SpinAxis,
		float SpinRadS);

	/** Turns the mesh about the rock's spin axis for DeltaSeconds; a broken rock does not move. */
	void AdvanceSpin(float DeltaSeconds);

private:
	/** The spin axis in the rock's own frame, unit length. */
	FVector SpinAxisLocal = FVector::UpVector;

	/** The mesh's turn speed about the spin axis, rad/s. */
	float SpinSpeedRadS = 0.f;
};
