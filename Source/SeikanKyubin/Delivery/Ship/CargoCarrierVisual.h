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

/** Why an item leaves the hold. */
enum class ECargoDetachReason : uint8
{
	Delivered,
	Dropped,
	/** A shooting gate took the cargo; it flies on without the ship. */
	Launched,
	/** The round ended and took the order off the board. */
	Withdrawn
};

/** How a ship shows the cargo its hold carries. At is the place of the pickup or the delivery. */
class SEIKANKYUBIN_API ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	virtual void AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At) = 0;
	virtual void DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At) = 0;
};
