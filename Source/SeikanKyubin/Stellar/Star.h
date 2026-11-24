#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stellar/StarLight.h"
#include "Stellar/StarMotion.h"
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
	FStarMotion Motion;
	float TimeScale = 1.f;
	/** The system actor's location and rotation; the star orbits around its Z axis. */
	FTransform SystemTransform = FTransform::Identity;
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
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category="Star")
	float GetBodyRadiusCm() const;
	/** Returns the star's collision sphere. */
	USphereComponent* GetCollisionSphere() const { return Collision; }

	/** Mesh radius of the class's PrimaryMesh, before Scale; unset when the class has no mesh. */
	static TOptional<float> GetBaseRadiusCmFromClass(TSubclassOf<AStar> StarClass);

	bool HasMotion() const;
	bool HasOrbitalMotion() const;
	/** Where the orbital motion puts the star after it has turned AngleDeg round the system's Z axis. */
	FVector GetOrbitPosition(double AngleDeg) const;
	/** The star as the planets' materials see it, at its current location. */
	FStarLightSource GetLightSource() const;
	/** The star's light at Location, faded as its point light fades. */
	FVector GetIlluminanceAt(const FVector& Location) const;

	/** Runs after each construction that applied the system's params: radius and collision are set. */
	UFUNCTION(BlueprintImplementableEvent, Category="Star")
	void OnInitializedFromSystem();

	UPROPERTY(VisibleInstanceOnly, Category="Star") FName StarId;
	UPROPERTY(VisibleInstanceOnly, Category="Transform") float Scale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Light") FStarLight Light;
	UPROPERTY(VisibleInstanceOnly, Category="Motion") FStarMotion Motion;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USphereComponent> Collision;
	/** Spins or sways the mesh and everything attached to it; the collision sphere and the light stay on Root. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> RotationPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PrimaryMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UPointLightComponent> LightSource;

private:
	void ApplyScaleAndCollision();
	void ApplyLight();
	FQuat PivotRotationAt(double ElapsedS) const;
	float TimeScale = 1.f;
	FTransform SystemTransform = FTransform::Identity;
	FVector SystemLocalLocation = FVector::ZeroVector;
	double ElapsedS = 0.0;
	bool bInitializedFromSystem = false;
	bool bReportedMissingMesh = false;
};
