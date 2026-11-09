#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/WorldBoundaryMath.h"
#include "WorldBoundaryVisualComponent.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

UCLASS()
class SEIKANKYUBIN_API UWorldBoundaryVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Custom Primitive Data contract with MI_WorldBoundary; the indices must match the material asset.
	static constexpr int32 BoundaryExtentIndex = 0;
	static constexpr int32 IsSphereIndex = 1;
	static constexpr int32 RippleAgeIndex = 2;
	static constexpr int32 ShipPositionIndex = 3;
	static constexpr int32 ContactPositionIndex = 7;

	UWorldBoundaryVisualComponent();
	bool InitializeBoundary(const WorldBoundaryMath::FBoundary& Boundary, AActor* Ship, UMaterialInterface* Material);
	void StartRipple(const FVector& ContactPoint);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Surface;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	TWeakObjectPtr<AActor> ShipActor;
	double RippleStartTime = -1.0;
	float DefaultFullDistanceCm = 0.f;
	bool bShowingAll = false;
};
