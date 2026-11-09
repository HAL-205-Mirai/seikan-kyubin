#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/PropertyText.h"
#include "Planet.generated.h"

class AStellarOrbitActor;
class UMaterialInterface;
class UPlanetVisualDefinition;
struct FPlanetVisualLayer;
class USceneComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FPlanetSpawnParams
{
	FName PlanetId;
	AStellarOrbitActor* Orbit = nullptr;
	float TimeScale = 1.f;
	float InitialPhaseDeg = 0.f;
	float OrbitalSpeedDegS = 0.f;
	FVector SpinAxis = FVector::UpVector;
	float SpinSpeedDegS = 0.f;
	float Scale = 1.f;
	float CollisionScale = 1.f;
};

USTRUCT()
struct FPlanetVisualMesh
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	// Relative to the planet scale: a layer scale, or a layer scale times a glow extent.
	float RelativeSize = 1.f;
};

UCLASS(Blueprintable)
class SEIKANKYUBIN_API APlanet : public AActor
{
	GENERATED_BODY()

public:
	APlanet();
	void InitializeFromSystem(const FPlanetSpawnParams& Params);

	UFUNCTION(BlueprintPure, Category="Planet")
	float GetBodyRadiusCm() const;

	UFUNCTION(BlueprintPure, Category="Collision")
	float GetCollisionRadiusCm() const;

	static TOptional<float> GetBaseRadiusCmFromClass(TSubclassOf<APlanet> PlanetClass);

	UPROPERTY(EditDefaultsOnly, Category="Visual") TObjectPtr<UPlanetVisualDefinition> VisualDefinition;
	UPROPERTY(EditDefaultsOnly, Category="Visual", meta=(GetOptions="GetVisualIdOptions")) FName VisualId;

	UFUNCTION() TArray<FPropertyTextFName> GetVisualIdOptions() const;

	UFUNCTION(BlueprintImplementableEvent, Category="Planet")
	void OnInitializedFromSystem();

	UPROPERTY(VisibleInstanceOnly, Category="Planet") FName PlanetId;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") TObjectPtr<AStellarOrbitActor> Orbit;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float TimeScale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float InitialPhaseDeg = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Orbit") float OrbitalSpeedDegS = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Rotation") FVector SpinAxis = FVector::UpVector;
	UPROPERTY(VisibleInstanceOnly, Category="Rotation") float SpinSpeedDegS = 0.f;
	UPROPERTY(VisibleInstanceOnly, Category="Transform") float Scale = 1.f;
	UPROPERTY(VisibleInstanceOnly, Category="Collision") float CollisionScale = 1.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> RotationPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PrimaryMesh;

private:
	void ApplyVisualDefinition();
	void AddGlowShells(const FPlanetVisualLayer& Layer, UStaticMesh* LayerMesh, UMaterialInterface* GlowMaterial);
	void DestroyVisualComponents();
	UStaticMeshComponent* AddVisualMesh(UStaticMesh* Mesh);
	void ApplyScaleAndCollision();
	void PlaceAtInitialPhase();

	// Every enabled layer after the primary one, and every glow shell.
	UPROPERTY(Transient) TArray<FPlanetVisualMesh> VisualMeshes;
	float PrimaryLayerScale = 1.f;
	bool bReportedMissingMesh = false;
	bool bReportedMissingVisual = false;
};
