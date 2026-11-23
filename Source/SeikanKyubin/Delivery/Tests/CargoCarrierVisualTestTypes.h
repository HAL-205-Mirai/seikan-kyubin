#pragma once

#include "CoreMinimal.h"
#include "Delivery/Ship/CargoCarrierVisual.h"
#include "UObject/Object.h"
#include "CargoCarrierVisualTestTypes.generated.h"

/** Records the calls a cargo hold makes on its carrier visual. */
UCLASS()
class UCargoCarrierVisualRecorder : public UObject, public ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	virtual void AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At) override
	{
		Attached.Add(Item);
		AttachedAt.Add(At);
	}

	virtual void DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At) override
	{
		DetachedIds.Add(ItemId.Value);
		DetachReasons.Add(Reason);
		DetachedAt.Add(At);
	}

	TArray<FCargoItem> Attached;
	TArray<FDeliveryPlaceRef> AttachedAt;
	TArray<int32> DetachedIds;
	TArray<ECargoDetachReason> DetachReasons;
	TArray<FDeliveryPlaceRef> DetachedAt;
};
