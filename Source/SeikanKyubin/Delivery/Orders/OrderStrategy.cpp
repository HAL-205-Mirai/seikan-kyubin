#include "Delivery/Orders/OrderStrategy.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/SpecialCargoRun.h"
#include "Stellar/StellarSystemDefinition.h"

TOptional<FOrderDraft> URandomPlanetPairStrategy::MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const
{
	const TArray<FDeliveryPlaceRef>& Allowed = Candidates.Allowed;
	const TOptional<FSpecialCargoPair> Pair = SpecialCargoRun::PickDistinctPair(Allowed.Num(), Stream);
	if (!Pair)
	{
		return {};
	}
	FOrderDraft Draft;
	Draft.CargoType = CargoType;
	Draft.PickupPlace = Allowed[Pair->PickupIndex];
	Draft.Destination.Kind = EDestinationKind::ShipArrival;
	Draft.Destination.Place = Allowed[Pair->DeliveryIndex];
	return Draft;
}

TOptional<FOrderDraft> UGateShotStrategy::MakeOrder(const FOrderCandidates& Candidates, FRandomStream& Stream) const
{
	if (!Candidates.bHasShootingGate || !PickupSystem)
	{
		return {};
	}
	const FName PickupSystemId = PickupSystem->GetFName();
	const TArray<FDeliveryPlaceRef> Pickups = Candidates.Allowed.FilterByPredicate([PickupSystemId](const FDeliveryPlaceRef& Place)
	{
		return Place.SystemId == PickupSystemId;
	});
	const TArray<FDeliveryPlaceRef> Targets = Candidates.All.FilterByPredicate([PickupSystemId](const FDeliveryPlaceRef& Place)
	{
		return Place.SystemId != PickupSystemId;
	});
	if (Pickups.IsEmpty() || Targets.IsEmpty())
	{
		return {};
	}
	FOrderDraft Draft;
	Draft.CargoType = CargoType;
	Draft.PickupPlace = Pickups[Stream.RandHelper(Pickups.Num())];
	Draft.Destination.Kind = EDestinationKind::ShipArrivalOrGateShot;
	Draft.Destination.Place = Targets[Stream.RandHelper(Targets.Num())];
	return Draft;
}
