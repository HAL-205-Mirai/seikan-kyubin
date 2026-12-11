#include "Delivery/Orders/OrderStrategy.h"

namespace OrderStrategyPrivate
{
	/** A random pickup and a random target that is not the pickup; unset when either has no candidate. */
	TOptional<FOrderDraft> PickPickupAndTarget(const FOrderCandidates& Candidates, FRandomStream& Stream,
		const TFunctionRef<bool(const FDeliveryPlaceRef&)> IsTarget)
	{
		if (Candidates.Pickups.IsEmpty())
		{
			return {};
		}
		FOrderDraft Draft;
		Draft.PickupPlace = Candidates.Pickups[Stream.RandHelper(Candidates.Pickups.Num())];
		const TArray<FDeliveryPlaceRef> Targets = Candidates.All.FilterByPredicate([&](const FDeliveryPlaceRef& Place)
		{
			return Place != Draft.PickupPlace && IsTarget(Place);
		});
		if (Targets.IsEmpty())
		{
			return {};
		}
		Draft.Destination.Place = Targets[Stream.RandHelper(Targets.Num())];
		return Draft;
	}
}

TOptional<FOrderDraft> URandomPlanetPairStrategy::MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream,
	EOrderRoute Route) const
{
	const bool bSameSystem = Scope == EPlanetPairScope::SameSystem;
	TOptional<FOrderDraft> Draft = OrderStrategyPrivate::PickPickupAndTarget(Candidates, Stream,
		[&Candidates, bSameSystem](const FDeliveryPlaceRef& Place)
		{
			return (Place.SystemId == Candidates.PickupSystemId) == bSameSystem;
		});
	if (Draft)
	{
		Draft->CargoType = CargoType;
		Draft->Destination.Kind = EDestinationKind::ShipArrival;
	}
	return Draft;
}

TOptional<FOrderDraft> UGateShotStrategy::MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream,
	EOrderRoute Route) const
{
	if (Route == EOrderRoute::ShipOrGate && !Candidates.bHasShootingGate)
	{
		return {};
	}
	TOptional<FOrderDraft> Draft = OrderStrategyPrivate::PickPickupAndTarget(Candidates, Stream,
		[&Candidates](const FDeliveryPlaceRef& Place)
		{
			return Place.SystemId != Candidates.PickupSystemId;
		});
	if (Draft)
	{
		Draft->CargoType = CargoType;
		Draft->Destination.Kind = Route == EOrderRoute::Ship ? EDestinationKind::ShipArrival
			: EDestinationKind::ShipArrivalOrGateShot;
	}
	return Draft;
}
