#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoItem.h"
#include "UObject/Interface.h"
#include "CargoCarrierVisual.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UCargoCarrierVisual : public UInterface
{
	GENERATED_BODY()
};

/** How a ship shows the cargo its hold carries. */
class SEIKANKYUBIN_API ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	virtual void AttachCargo(const FCargoItem& Item) = 0;
	virtual void DetachCargo(FCargoItemId ItemId) = 0;
};
