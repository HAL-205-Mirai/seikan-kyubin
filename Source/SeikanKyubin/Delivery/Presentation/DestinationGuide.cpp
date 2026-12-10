#include "Delivery/Presentation/DestinationGuide.h"

#include "Delivery/Orders/DeliveryOrder.h"

namespace DestinationGuide
{
	namespace TripPrivate
	{
		struct FTrip
		{
			FVector FirstWaypoint = FVector::ZeroVector;
			double LengthCm = 0.0;
		};

		// The ride itself counts as free: the flow carries the ship far faster than it flies.
		FTrip ShortestTrip(const FVector& From, const FVector& Destination, TConstArrayView<FExpresswayEnds> Expressways)
		{
			FTrip Shortest{ Destination, FVector::Distance(From, Destination) };
			const auto ConsiderRide = [&](const FVector& Entrance, const FVector& Exit)
			{
				const double LengthCm = FVector::Distance(From, Entrance) + FVector::Distance(Exit, Destination);
				if (LengthCm < Shortest.LengthCm)
				{
					Shortest = { Entrance, LengthCm };
				}
			};
			for (const FExpresswayEnds& Expressway : Expressways)
			{
				if (Expressway.bRidden)
				{
					continue;
				}
				ConsiderRide(Expressway.GateA, Expressway.GateB);
				ConsiderRide(Expressway.GateB, Expressway.GateA);
			}
			return Shortest;
		}
	}

	TArray<FStop> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders, TConstArrayView<FOrderId> OrdersInFlight)
	{
		const bool bAnyOrderCarried = Orders.ContainsByPredicate([](const UDeliveryOrder* Order)
		{
			return Order->GetState() == EOrderState::Carrying;
		});
		TArray<FStop> Stops;
		for (const UDeliveryOrder* Order : Orders)
		{
			if (Order->GetState() == EOrderState::Offered && !bAnyOrderCarried)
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

	TOptional<FVector> NextWaypoint(const FVector& From, TConstArrayView<FVector> Destinations,
		TConstArrayView<FExpresswayEnds> Expressways)
	{
		using namespace TripPrivate;

		TOptional<FTrip> Shortest;
		for (const FVector& Destination : Destinations)
		{
			const FTrip Trip = ShortestTrip(From, Destination, Expressways);
			if (!Shortest.IsSet() || Trip.LengthCm < Shortest->LengthCm)
			{
				Shortest = Trip;
			}
		}
		return Shortest.IsSet() ? TOptional<FVector>(Shortest->FirstWaypoint) : TOptional<FVector>();
	}
}
