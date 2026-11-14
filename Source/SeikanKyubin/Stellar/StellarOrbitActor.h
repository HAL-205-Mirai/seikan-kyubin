#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StellarOrbitActor.generated.h"

class APlanet;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
struct FOrbitDefinition;

UCLASS()
class SEIKANKYUBIN_API AStellarOrbitActor : public AActor
{
	GENERATED_BODY()

public:
	AStellarOrbitActor();

	// Generation supplies OrbitWorld with unit scale before initializing this actor.
	void InitializeFromDefinition(const FOrbitDefinition& Definition, UMaterialInterface* InLineMaterial);

	UFUNCTION(BlueprintPure, Category="Orbit") FVector GetOrbitPosition(float PhaseDeg) const;

	UPROPERTY(VisibleAnywhere, Category="Orbit") FName OrbitId;
	UPROPERTY(Transient, DuplicateTransient, VisibleInstanceOnly, Category="Orbit") TArray<TObjectPtr<APlanet>> Planets;
	UPROPERTY(VisibleAnywhere, Category="Orbit") float SemiMajorAxis = 0.f;
	UPROPERTY(VisibleAnywhere, Category="Orbit") float SemiMinorAxis = 0.f;
	/** Material of the line ribbon; it sets the width, colour and opacity. Empty draws no line. */
	UPROPERTY(VisibleAnywhere, Category="Orbit|Lines") TObjectPtr<UMaterialInterface> LineMaterial;
	UPROPERTY(EditAnywhere, Category="Orbit|Lines", meta=(ClampMin="3")) int32 LineSegments = 256;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void RebuildLineMesh();

	UPROPERTY(VisibleAnywhere, Category="Orbit") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Orbit") TObjectPtr<UProceduralMeshComponent> OrbitLine;
};
