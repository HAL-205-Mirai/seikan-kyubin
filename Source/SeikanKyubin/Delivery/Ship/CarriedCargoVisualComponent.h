#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Ship/CargoCarrierVisual.h"
#include "CarriedCargoVisualComponent.generated.h"

class UCargoTypeDefinition;
class UStaticMeshComponent;
class USpinHandoverMotion;

/** One carried item's mesh and the type it was built from. */
USTRUCT()
struct FCarriedCargoMesh
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<const UCargoTypeDefinition> Type;
};

/**
 * Shows each carried item as a static mesh on the ship's visual root, from the item type's Look. When the type has a
 * pickup or delivery motion and the place's planet exists, the owner's UCargoHandoverMotionComponent plays it with
 * the mesh; a delivered mesh is handed over to it instead of being destroyed. A dropped or launched mesh is destroyed
 * at once and cancels a running motion.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCarriedCargoVisualComponent : public UActorComponent, public ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	virtual void AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At) override;
	virtual void DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void DestroyMeshOfItem(FCargoItemId ItemId);

	/** Plays Motion on the owner's handover motion component; false without a motion, a planet or the component. */
	bool PlayHandoverMotion(const USpinHandoverMotion* Motion, UStaticMeshComponent* Mesh, const FDeliveryPlaceRef& At) const;

	UPROPERTY(Transient)
	TMap<int32, FCarriedCargoMesh> CargoByItem;
};
