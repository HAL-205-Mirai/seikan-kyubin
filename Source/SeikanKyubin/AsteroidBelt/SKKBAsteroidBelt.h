#pragma once

#include "AsteroidBelt/AsteroidBeltLayout.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SKKBAsteroidBelt.generated.h"

class ASKKBAsteroid;
class ASKKBShipPawn;
class AStar;
class AStellarSystemActor;
class UInstancedStaticMeshComponent;
class ULineBatchComponent;

/**
 * A belt of breakable asteroids. It places rocks once (AsteroidBeltLayout.h) around a stellar system's star, or around
 * itself without a system, spawns one ASKKBAsteroid per rock, turns the whole belt about the centre on OrbitPeriodS and
 * spins every rock. The player's ship resetting restores every rock; skkb.AsteroidBelt.Restore does it by hand.
 */
UCLASS(Blueprintable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD, Cooking,
	WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ASKKBAsteroidBelt : public AActor
{
	GENERATED_BODY()

public:
	ASKKBAsteroidBelt();

	/** The system the ring or sphere is laid out in; unset uses this belt's own frame. A box always uses its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Frame")
	TObjectPtr<AStellarSystemActor> StellarSystem;

	/** The system's star at the centre; None picks the system's only star. An unknown id falls back to the system. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Frame")
	FName StarId;

	/** The volume the rocks fill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout")
	ESKKBBeltShape Shape = ESKKBBeltShape::Ring;

	/** Ring: the inner radius of the flat ring, in the belt's XY plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float InnerRadiusCm = 0.f;

	/** Ring: the outer radius of the flat ring, in the belt's XY plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float OuterRadiusCm = 0.f;

	/** Ring: half the ring's height above and below the plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float HalfHeightCm = 0.f;

	/** Box: half the box's size on each axis, in the belt's own frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (Units = "cm"))
	FVector BoxExtentCm = FVector::ZeroVector;

	/** Sphere: the inner radius of the shell; 0 fills the sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float SphereInnerRadiusCm = 0.f;

	/** Sphere: the outer radius of the shell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float SphereOuterRadiusCm = 0.f;

	/**
	 * How many rocks the belt aims for; the dense arcs count among them. Placement costs O(Count^2 x MaxPlacementTries)
	 * on every editor rebuild, hence the 2000 cap.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout",
		meta = (ClampMin = "0", ClampMax = "2000", UIMax = "2000"))
	int32 Count = 0;

	/** Seeds every draw: the same seed and the same belt make the same layout. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout")
	int32 Seed = 0;

	/** The sizes a rock may be; a rock draws one by weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout")
	TArray<FSKKBRockSize> Sizes;

	/** Ring only: the number of dense arcs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0"))
	int32 DenseArcCount = 0;

	/** Ring only: the number of largest rocks in each dense arc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0"))
	int32 DenseArcRocks = 0;

	/** Ring only: the spacing between rocks along each dense arc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float DenseArcSpacingCm = 0.f;

	/** The least gap between two rocks, and between a rock and a body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "0", Units = "cm"))
	float ClearanceCm = 0.f;

	/** How many candidate points a rock tries before it is left out; placement warns about the ones left out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Layout", meta = (ClampMin = "1"))
	int32 MaxPlacementTries = 1;

	/** The least gap between a rock and a level's player start, which sits where the player must not die. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Placement", meta = (ClampMin = "0", Units = "cm"))
	float PlayerStartClearanceCm = 1000.f;

	/** What the rocks look like; empty or missing meshes use the engine sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Look")
	TArray<FSKKBRockLook> Looks;

	/** The rock actor the belt spawns; a Blueprint child may add a break effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Look")
	TSubclassOf<ASKKBAsteroid> AsteroidClass;

	/** Rocks farther than this from the camera are not drawn; 0 draws them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Look", meta = (ClampMin = "0", Units = "cm"))
	float MaxDrawDistanceCm = 0.f;

	/** Seconds for one turn about the centre; 0 keeps the belt still. A box never turns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Motion",
		meta = (ClampMin = "0", Units = "s", EditCondition = "Shape != ESKKBBeltShape::Box"))
	float OrbitPeriodS = 600.f;

	/** The range a rock's spin speed is drawn from, rad/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Motion")
	FFloatInterval SpinRadSRange = FFloatInterval(0.1f, 0.6f);

	/** Draws the rocks in the editor; play never shows the preview. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Debug")
	bool bDrawPreview = true;

	/** Draws the shape's range in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Asteroid Belt|Debug")
	bool bDrawRange = true;

	/** Rebuilds the preview and the range lines, for a change the editor does not report, such as a planet moving. */
	UFUNCTION(CallInEditor, Category = "Asteroid Belt|Debug")
	void RefreshPreview();

	/** The belt frame at the current orbit angle: the centre, the frame rotation and the belt's turn, unit scale. */
	FTransform GetBeltFrame() const;

	/** The rocks this belt's settings place now, in the belt's frame; what BeginPlay spawns. */
	TArray<FSKKBBeltRock> GenerateRocks() const;

	/** The rocks spawned when play began; empty before BeginPlay and after EndPlay. */
	const TArray<TObjectPtr<ASKKBAsteroid>>& GetRocks() const { return Rocks; }

	/** The editor previews, one per look; empty in a cooked game. */
	const TArray<TObjectPtr<UInstancedStaticMeshComponent>>& GetPreviews() const
	{
#if WITH_EDITORONLY_DATA
		return Previews;
#else
		static const TArray<TObjectPtr<UInstancedStaticMeshComponent>> Empty;
		return Empty;
#endif
	}

	/** Restores every rock: the player's ship reset calls it, so does skkb.AsteroidBelt.Restore. */
	UFUNCTION(BlueprintCallable, Category = "Asteroid Belt")
	void RestoreAll();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Reads the player ship's OnReset into RestoreAll the first time it is found. */
	void TryBindPlayerShip();
	void UpdateCentreTickPrerequisite();

	/** Caches the authored transform: play moves the actor to the belt frame, so the frame reads this instead. */
	void CacheBaseTransform();

	/** The system's star: by StarId, or the system's only star when StarId is None; null for any other case. */
	AStar* FindBeltStar() const;

	/** What the frame is centred on: the star, else the system actor, else this actor; this actor for a box. */
	const AActor* FindCentreActor() const;

	FVector GetCentre() const;
	FQuat GetFrameRotation() const;

	FSKKBBeltLayoutParams MakeLayoutParams() const;

	/** The bodies and player starts to keep clear of, in the belt's frame; a box also gets moving bodies' paths. */
	TArray<FSphere> GatherObstacles(const FTransform& Frame) const;

	void SpawnRocks(const TArray<FSKKBBeltRock>& Generated);

#if WITH_EDITOR
	void DrawPreview(const TArray<FSKKBBeltRock>& Generated);
	void DrawEditorLines();
#endif

	/** The rocks spawned when play began; destroyed with the belt. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASKKBAsteroid>> Rocks;

#if WITH_EDITORONLY_DATA
	/** The ISM previews, one per look; created and kept by the editor only. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Previews;

	/** Editor only: the range lines. */
	UPROPERTY()
	TObjectPtr<ULineBatchComponent> EditorLines;
#endif

	/** The authored location and rotation. */
	FVector BaseLocation = FVector::ZeroVector;
	FQuat BaseRotation = FQuat::Identity;

	/** The belt's turn about the centre, rad. */
	float OrbitAngleRad = 0.f;

	/** The player ship whose reset restores the rocks. */
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
	TWeakObjectPtr<AActor> TickCentre;
	bool bWarnedMissingLook = false;
};
