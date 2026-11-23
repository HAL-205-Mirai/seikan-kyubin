#include "Delivery/Presentation/DestinationGuide.h"

#include "Delivery/Orders/DeliveryOrder.h"

namespace DestinationGuide
{
	TArray<FDeliveryPlaceRef> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders)
	{
		TArray<FDeliveryPlaceRef> Stops;
		for (const UDeliveryOrder* Order : Orders)
		{
			if (Order->GetState() == EOrderState::Offered)
			{
				Stops.Add(Order->GetPickupPlace());
			}
			else if (Order->GetState() == EOrderState::Carrying)
			{
				for (const FDeliveryDestination& Destination : Order->GetDestinations())
				{
					if (!Destination.bServed)
					{
						Stops.Add(Destination.Place);
					}
				}
			}
		}
		return Stops;
	}

	TOptional<FVector> ClosestLocation(const FVector& From, TConstArrayView<FVector> Locations)
	{
		TOptional<FVector> Closest;
		for (const FVector& Location : Locations)
		{
			if (!Closest.IsSet() || FVector::DistSquared(From, Location) < FVector::DistSquared(From, *Closest))
			{
				Closest = Location;
			}
		}
		return Closest;
	}
}
