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

	FOrderId OrderId;

	/** The ship model's roll as the cargo has followed it, in degrees; unset until its first step. */
	TOptional<float> RollDeg;
};

/**
 * Shows each carried item as a static mesh on the ship's visual root, from the item type's Look. A type with a
 * CarryMotion moves its mesh by it every frame, after the ship, except while a handover motion plays. When the type has a
 * pickup or delivery motion and the place's planet exists, the owner's UCargoHandoverMotionComponent plays it with
 * the mesh; a delivered mesh is handed over to it instead of being destroyed. A drop or a launch cancels a running
 * motion; a launched mesh is detached and handed over to the game state's UCargoShotVisualComponent, which flies it on.
 * A dropped mesh, or a launched one in a world without that component, is destroyed at once.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCarriedCargoVisualComponent : public UActorComponent, public ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	UCarriedCargoVisualComponent();

	virtual void AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At) override;
	virtual void DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At) override;

	/** Moves every mesh whose type has a CarryMotion one step; TickComponent calls it with the frame time. */
	void AdvanceCarryMotion(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void DestroyMeshOfItem(FCargoItemId ItemId);

	/** Detaches the item's mesh and hands it to the game state's UCargoShotVisualComponent; false without either. */
	bool HandMeshToCargoShotVisual(FCargoItemId ItemId);

	/** Plays Motion on the owner's handover motion component; false without a motion, a planet or the component. */
	bool PlayHandoverMotion(const USpinHandoverMotion* Motion, UStaticMeshComponent* Mesh, const FDeliveryPlaceRef& At) const;

	UPROPERTY(Transient)
	TMap<int32, FCarriedCargoMesh> CargoByItem;

	float CarryElapsedS = 0.f;
};
