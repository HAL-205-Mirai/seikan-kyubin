#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "DeliveryRouterComponent.generated.h"

class APawn;

/** Turns a reported arrival into a served destination on the owner's UOrderBoardComponent. Never judges positions. */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UDeliveryRouterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Serves the order's unserved ShipArrival destination at Place while it is Carrying, then completes the order. */
	bool ReportShipArrival(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place);
};
