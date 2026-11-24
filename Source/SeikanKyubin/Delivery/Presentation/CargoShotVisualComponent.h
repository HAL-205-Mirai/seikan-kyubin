#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CargoShotVisualComponent.generated.h"

class UStaticMeshComponent;
struct FCargoShot;

/**
 * Draws the cargo in flight: one mesh per shot of the owner's UCargoShotComponent, moved along the straight line from
 * the gate to the planet. A shot that is gone, landed or cancelled, loses its mesh. Changes nothing in the round.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoShotVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoShotVisualComponent();

	/** Matches the meshes to the shots now; TickComponent calls it. */
	void Refresh();

	int32 GetMeshCount() const { return MeshByOrder.Num(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UStaticMeshComponent* CreateMesh(const FCargoShot& Shot) const;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UStaticMeshComponent>> MeshByOrder;
};
