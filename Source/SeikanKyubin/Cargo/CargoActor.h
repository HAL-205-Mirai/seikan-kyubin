#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CargoActor.generated.h"

class UCargoDefinition;
class UStaticMeshComponent;

/**
 * One cargo. While held, the ring owns the actor's transform; the cargo only turns its mesh about its own centre, so
 * the actor's transform stays free for the ring (and for a later launch).
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ACargoActor : public AActor
{
	GENERATED_BODY()

public:
	ACargoActor();

	/** Null keeps the class default look (a cube with its own material). SizeScale multiplies DisplayEdgeCm. */
	UFUNCTION(BlueprintCallable, Category = "Cargo")
	void SetDefinition(const UCargoDefinition* NewDefinition, float SizeScale = 1.f);

	UFUNCTION(BlueprintPure, Category = "Cargo")
	const UCargoDefinition* GetDefinition() const { return Definition; }

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo")
	TObjectPtr<const UCargoDefinition> Definition;
};
