#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"

class UDeliveryOrder;

namespace DestinationGuide
{
	/** The places the player can go next: an Offered order's pickup place and a Carrying order's unserved destinations. */
	SEIKANKYUBIN_API TArray<FDeliveryPlaceRef> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders);

	/** The location nearest From; unset when Locations is empty. */
	SEIKANKYUBIN_API TOptional<FVector> ClosestLocation(const FVector& From, TConstArrayView<FVector> Locations);
}
