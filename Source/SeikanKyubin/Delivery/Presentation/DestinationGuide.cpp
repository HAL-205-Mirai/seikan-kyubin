#include "Delivery/Presentation/DestinationGuide.h"

#include "Delivery/Orders/DeliveryOrder.h"

namespace DestinationGuide
{
	TArray<FStop> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders, TConstArrayView<FOrderId> OrdersInFlight)
	{
		TArray<FStop> Stops;
		for (const UDeliveryOrder* Order : Orders)
		{
			if (Order->GetState() == EOrderState::Offered)
			{
				Stops.Add({ EStopKind::Planet, Order->GetPickupPlace() });
			}
			else if (Order->GetState() == EOrderState::Carrying && Order->GetActiveShotId() == 0 && !OrdersInFlight.Contains(Order->GetId()))
			{
				for (const FDeliveryDestination& Destination : Order->GetDestinations())
				{
					if (!Destination.bServed)
					{
						if (Destination.SupportsDeliveryMethod(EDestinationKind::ShipArrival))
						{
							Stops.Add({ EStopKind::Planet, Destination.Place });
						}
						if (Destination.SupportsDeliveryMethod(EDestinationKind::GateShot))
						{
							Stops.Add({ EStopKind::ShootingGate, Destination.Place });
						}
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
