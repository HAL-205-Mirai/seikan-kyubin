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
	 * Where the player can go next. While an order is carried: its unserved ShipArrival planets, and a shooting gate for
	 * its unserved GateShot destination. Otherwise: every Offered order's pickup planet. An order in OrdersInFlight has
	 * its cargo on the way to the planet already and gives no stop.
	 */
	SEIKANKYUBIN_API TArray<FStop> CurrentStops(const TArray<TObjectPtr<UDeliveryOrder>>& Orders,
		TConstArrayView<FOrderId> OrdersInFlight);

	/** The two gates of an expressway, in world space; a ride goes either way. */
	struct FExpresswayEnds
	{
		FVector GateA = FVector::ZeroVector;
		FVector GateB = FVector::ZeroVector;
		/** The ship rides this expressway now: it is never offered as a ride, so no entrance behind the ship is chosen. */
		bool bRidden = false;
	};

	/** A stop at one place in the world; a shooting gate stop has one location per gate. */
	struct FStopLocation
	{
		FStop Stop;
		FVector Location = FVector::ZeroVector;
	};

	/** The stop the guide points to, and where to fly first for it. */
	struct FTarget
	{
		FStop Stop;
		FVector FirstWaypoint = FVector::ZeroVector;
	};

	/**
	 * The candidate with the shortest trip from From, and where to fly first for it: its location, or the entrance of
	 * an expressway that is not ridden when riding it shortens the trip. Unset when Candidates is empty.
	 */
	SEIKANKYUBIN_API TOptional<FTarget> ChooseTarget(const FVector& From, TConstArrayView<FStopLocation> Candidates,
		TConstArrayView<FExpresswayEnds> Expressways);

	/** ChooseTarget's first waypoint for plain locations, which carry no stop. Unset when Destinations is empty. */
	SEIKANKYUBIN_API TOptional<FVector> NextWaypoint(const FVector& From, TConstArrayView<FVector> Destinations,
		TConstArrayView<FExpresswayEnds> Expressways);
}
