#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoSourceActor.h"
#include "Cargo/CargoSourceList.h"
#include "GameFramework/Actor.h"
#include "CargoSourceSpawner.generated.h"

class AStellarSystemActor;
class UCargoSource;

/**
 * The one cargo actor a level holds. It makes a source actor for each item of its cargo source list, round the system
 * actor its item names: in the editor world for the preview, and in play before the source actors begin play.
 */
UCLASS(Blueprintable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD, Cooking,
	WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ACargoSourceSpawner : public AActor
{
	GENERATED_BODY()

public:
	ACargoSourceSpawner();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner")
	TObjectPtr<UCargoSourceList> Sources;

	/** Each item draws from this plus its index in the list, so a longer list keeps the cargo before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner")
	int32 Seed = 12345;

	/** Cargo farther than this from the camera are not drawn, in the editor preview and in play; 0 draws them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner", meta = (ClampMin = "0", Units = "cm"))
	float MaxDrawDistanceCm = 0.f;

	/** Draws the start points in the editor; play never shows them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner|Debug")
	bool bDrawPreview = true;

	/** Draws each item's range in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner|Debug")
	bool bDrawRange = true;

	/** Draws each cargo's orbit in the editor. In play, skkb.CargoSources.ShowOrbits 1 draws them instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Spawner|Debug")
	bool bDrawOrbits = false;

	/** Makes the source actors again, for a change the editor does not report, such as a planet moving. */
	UFUNCTION(CallInEditor, Category = "Cargo|Spawner|Debug")
	void RefreshPreview();

	const TArray<TObjectPtr<ACargoSourceActor>>& GetSourceActors() const { return SourceActors; }

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void UnregisterAllComponents(bool bForReregister = false) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Destroys the source actors and makes one for each item whose centre actor exists in the world; the others are logged in play and left out. */
	void RebuildSourceActors();
	void DestroySourceActors();
	void SpawnSourceActor(const FCargoSourceActorSetup& Setup, AActor& CentreActor);
	/** The actor in the world that has the item's System as its definition; null if none. */
	AStellarSystemActor* FindSystemActor(const UCargoSource& Source) const;
	TArray<FSphere> GatherObstacles() const;
	/** The distances from the centre that each moving planet or star passes through, grown by its radius. While the centre itself moves, still bodies sweep distances too. */
	TArray<TInterval<double>> GatherSweptRadii(const AActor& CentreActor) const;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Spawner")
	TArray<TObjectPtr<ACargoSourceActor>> SourceActors;
};
