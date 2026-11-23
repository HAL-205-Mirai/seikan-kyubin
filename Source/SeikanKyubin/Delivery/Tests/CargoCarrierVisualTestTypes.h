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
	virtual void AttachCargo(const FCargoItem& Item) override { Attached.Add(Item); }
	virtual void DetachCargo(FCargoItemId ItemId) override { DetachedIds.Add(ItemId.Value); }

	TArray<FCargoItem> Attached;
	TArray<int32> DetachedIds;
};
