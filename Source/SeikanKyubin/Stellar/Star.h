#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stellar/StarLight.h"
#include "Star.generated.h"

class UPointLightComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

struct FStarSpawnParams
{
	FName StarId;
	float Scale = 1.f;
	FStarLight Light;
};

// Bodies are transient and rebuilt from the system definition, so actor-level settings would never persist.
UCLASS(Blueprintable, HideCategories=(Rendering, Actor, Replication, Networking, Input, Physics, Game, HLOD, Cooking, DataLayers, WorldPartition, LevelInstance, Tick))
class SEIKANKYUBIN_API AStar : public AActor
{
	GENERATED_BODY()

public:
	AStar();
	/** Stores the system's params; call it between SpawnActorDeferred and FinishSpawning, whose construction applies them. */
	void InitializeFromSystem(const FStarSpawnParams& Params);

	UFUNCTION(BlueprintPure, Category="Star")
	float GetBodyRadiusCm() const;

	/** Runs after each construction that applied the system's params: radius and collision are set. */
	UFUNCTION(BlueprintImplementableEvent, Category="Star")
	void OnInitializedFromSystem();

	UPROPERTY(VisibleInstanceOnly, Category="Star") FName StarId;
	UPROPERTY(VisibleInstanceOnly, Category="Transform") float Scale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Light") FStarLight Light;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PrimaryMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UPointLightComponent> LightSource;

private:
	void ApplyScaleAndCollision();
	void ApplyLight();
	bool bInitializedFromSystem = false;
	bool bReportedMissingMesh = false;
};
