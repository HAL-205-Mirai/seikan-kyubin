#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Ship/CargoCarrierVisual.h"
#include "CarriedCargoVisualComponent.generated.h"

class UStaticMeshComponent;

/** Shows each carried item as a static mesh on the ship's visual root, from the item type's Look. */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCarriedCargoVisualComponent : public UActorComponent, public ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	virtual void AttachCargo(const FCargoItem& Item) override;
	virtual void DetachCargo(FCargoItemId ItemId) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UStaticMeshComponent>> MeshByItem;
};
