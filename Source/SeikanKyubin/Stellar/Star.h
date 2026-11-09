#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Star.generated.h"

class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

struct FStarSpawnParams
{
	FName StarId;
	float Scale = 1.f;
};

UCLASS(Blueprintable)
class SEIKANKYUBIN_API AStar : public AActor
{
	GENERATED_BODY()

public:
	AStar();
	void InitializeFromSystem(const FStarSpawnParams& Params);

	UFUNCTION(BlueprintPure, Category="Star")
	float GetBodyRadiusCm() const;

	UFUNCTION(BlueprintImplementableEvent, Category="Star")
	void OnInitializedFromSystem();

	UPROPERTY(VisibleInstanceOnly, Category="Star") FName StarId;
	UPROPERTY(VisibleInstanceOnly, Category="Transform") float Scale = 1.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PrimaryMesh;

private:
	void ApplyScaleAndCollision();
	bool bReportedMissingMesh = false;
};
