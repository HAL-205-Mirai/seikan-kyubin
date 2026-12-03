#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DestinationArrowActor.generated.h"

class UDestinationArrowConfig;
class UDestinationArrowLook;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The HUD destination arrow's mesh, drawn by the main view. It is attached to the player camera, and its owner places it
 * relative to the camera each frame. Reads no order.
 */
UCLASS(NotPlaceable, Transient)
class SEIKANKYUBIN_API ADestinationArrowActor : public AActor
{
	GENERATED_BODY()

public:
	ADestinationArrowActor();

	virtual void Tick(float DeltaSeconds) override;

	void Initialize(const UDestinationArrowConfig& Config);
	/** Places the arrow relative to the camera it is attached to and shows it for this frame. */
	void Refresh(const FTransform& RelativeToCamera);
	void ApplyLook(const UDestinationArrowLook& Look);
	void Hide();

private:
	UPROPERTY(VisibleAnywhere, Category="Destination Arrow")
	TObjectPtr<UStaticMeshComponent> ArrowMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ArrowMaterial;

	uint64 LastRefreshFrame = 0;
};
