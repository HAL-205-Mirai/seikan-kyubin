#include "Delivery/Orders/OrderStrategy.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/SpecialCargoRun.h"

TOptional<FOrderDraft> URandomPlanetPairStrategy::MakeOrder(TConstArrayView<FDeliveryPlaceRef> Candidates,
	FRandomStream& Stream) const
{
	const TOptional<FSpecialCargoPair> Pair = SpecialCargoRun::PickDistinctPair(Candidates.Num(), Stream);
	if (!Pair)
	{
		return {};
	}
	FOrderDraft Draft;
	Draft.CargoType = CargoType;
	Draft.PickupPlace = Candidates[Pair->PickupIndex];
	Draft.Destination.Kind = EDestinationKind::ShipArrival;
	Draft.Destination.Place = Candidates[Pair->DeliveryIndex];
	return Draft;
}
