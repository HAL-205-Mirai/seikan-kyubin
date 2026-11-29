#include "Delivery/Round/DeliveryEventsComponent.h"

void UDeliveryEventsComponent::Publish(const FDeliveryFact& Fact)
{
	OnFact.Broadcast(Fact);
}
