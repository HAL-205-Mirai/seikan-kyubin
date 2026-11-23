#include "Delivery/Round/DeliveryRouterComponent.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"

bool UDeliveryRouterComponent::ReportShipArrival(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place)
{
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	UDeliveryOrder* Order = Board ? Board->FindOrder(OrderId) : nullptr;
	if (!Order || !Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, Place))
	{
		return false;
	}
	if (UDeliveryEventsComponent* Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>())
	{
		Events->Publish(MakeDeliveryFact(GetWorld(), DeliveryTags::CargoDelivered, Ship, OrderId, Order->GetCargoType(), Place));
	}
	Board->Complete(OrderId);
	return true;
}
