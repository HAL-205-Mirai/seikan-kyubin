#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"

class UDeliveryOrder;

namespace DestinationGuide
{
	enum class EStopKind : uint8
	{
		/** Go to Place's planet. */
		Planet,
		/** Go to a shooting gate; Place is the planet the gate shoots the cargo to. */
		ShootingGate
	};

	struct FStop
	{
		EStopKind Kind = EStopKind::Planet;
		FDeliveryPlaceRef Place;

		bool operator==(const FStop& Other) const { return Kind == Other.Kind && Place == Other.Place; }
	};

	/**
	 * Where the player can go next: an Offered order's pickup planet, a Carrying order's unserved ShipArrival planets,
	 * and a shooting gate for a Carrying order's unserved GateShot destination. An order in OrdersInFlight has its
	 * cargo on the way to the planet already and gives no stop.
	 */
	SEIKANKYUBIN_API TArray<FStop> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders,
		TConstArrayView<FOrderId> OrdersInFlight);

	/** The location nearest From; unset when Locations is empty. */
	SEIKANKYUBIN_API TOptional<FVector> ClosestLocation(const FVector& From, TConstArrayView<FVector> Locations);
}
