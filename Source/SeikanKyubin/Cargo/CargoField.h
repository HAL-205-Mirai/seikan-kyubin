#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "GameFramework/Actor.h"
#include "CargoField.generated.h"

class UCargoDefinition;
class UInstancedStaticMeshComponent;

/**
 * Free cargo scattered in a shell around OrbitCentre. Each cargo floats on its own great circle through its start
 * point, centred on OrbitCentre wherever it moves. The editor previews the start points; play spawns the cargo there.
 */
UCLASS(Blueprintable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD, Cooking,
	WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ACargoField : public AActor
{
	GENERATED_BODY()

public:
	ACargoField();

	/** The actor the cargo circle, such as the star or a planet; unset uses this field's location. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TObjectPtr<AActor> OrbitCentre;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MinRadiusCm = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MaxRadiusCm = 23200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0"))
	int32 Count = 60;

	/** Each cargo draws from its own seed made from this and its index, so a larger Count keeps the cargo before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	int32 Seed = 12345;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm/s"))
	float MinSpeedCmS = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxSpeedCmS = 1000.f;

	/** The least gap between a start point and a planet's bounds or a player start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float ClearanceCm = 1000.f;

	/** Start points tried per cargo; a cargo with no free point is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "1"))
	int32 MaxPlacementTries = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TSubclassOf<ACargoActor> CargoClass;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TObjectPtr<UCargoDefinition> Definition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0.01"))
	float CargoScale = 1.f;

	/** Draws the start points in the editor; play never shows them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Preview")
	bool bDrawPreview = true;

	/** The orbits for this field's settings, each with its start point outside every obstacle grown by ClearanceCm. */
	TArray<FCargoOrbit> GenerateOrbits(const TArray<FSphere>& Obstacles) const;

	const TArray<TObjectPtr<ACargoActor>>& GetCargo() const { return Cargo; }

	UInstancedStaticMeshComponent* GetPreview() const { return Preview; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

private:
	FVector GetCentre() const;
	TArray<FSphere> GatherObstacles() const;
	bool IsClear(const FVector& Point, const TArray<FSphere>& Obstacles) const;
	void RefreshPreview();

	/** Editor only: the start points, drawn with the cargo's look. Kept out of the Details panel. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Preview;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo|Field")
	TArray<TObjectPtr<ACargoActor>> Cargo;
};
