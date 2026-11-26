#include "Misc/AutomationTest.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDestinationGuideSpec, "SKKB.Delivery.DestinationGuide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FDeliveryPlaceRef PlanetA{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") };
	const FDeliveryPlaceRef PlanetB{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetB") };
	const FDeliveryPlaceRef PlanetC{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetC") };
	const FDeliveryPlaceRef PlanetD{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetD") };

	UDeliveryOrder* MakeOrder(const FDeliveryPlaceRef& Pickup, const FDeliveryPlaceRef& Dropoff,
		EDestinationKind Kind = EDestinationKind::ShipArrival, int32 IdValue = 1) const
	{
		FDeliveryDestination Destination;
		Destination.Kind = Kind;
		Destination.Place = Dropoff;
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Order->Initialize(FOrderId{ IdValue }, nullptr, Pickup, Destination);
		return Order;
	}

	UDeliveryOrder* MakeCarryingOrder(const FDeliveryPlaceRef& Pickup, const FDeliveryPlaceRef& Dropoff,
		EDestinationKind Kind = EDestinationKind::ShipArrival, int32 IdValue = 1) const
	{
		UDeliveryOrder* Order = MakeOrder(Pickup, Dropoff, Kind, IdValue);
		Order->TryPickUp();
		return Order;
	}

	static DestinationGuide::FStop PlanetStop(const FDeliveryPlaceRef& Place)
	{
		return { DestinationGuide::EStopKind::Planet, Place };
	}

	static DestinationGuide::FStop GateStop(const FDeliveryPlaceRef& Target)
	{
		return { DestinationGuide::EStopKind::ShootingGate, Target };
	}

	void ExpectStops(const TCHAR* What, const TArray<TObjectPtr<UDeliveryOrder>>& Orders, const TArray<DestinationGuide::FStop>& Expected,
		TConstArrayView<FOrderId> OrdersInFlight = {})
	{
		const TArray<DestinationGuide::FStop> Stops = DestinationGuide::CurrentStops(Orders, OrdersInFlight);
		if (TestEqual(*FString::Printf(TEXT("%s: count"), What), Stops.Num(), Expected.Num()))
		{
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("%s: stop %d is %s"), What, Index, *Expected[Index].Place.PlanetId.ToString()), Stops[Index] == Expected[Index]);
			}
		}
	}

END_DEFINE_SPEC(FDestinationGuideSpec)

void FDestinationGuideSpec::Define()
{
	Describe("CurrentStops", [this]()
	{
		It("has no stop without an order", [this]()
		{
			ExpectStops(TEXT("no order"), {}, {});
		});

		It("gives an Offered order's pickup place", [this]()
		{
			ExpectStops(TEXT("offered"), { MakeOrder(PlanetA, PlanetB) }, { PlanetStop(PlanetA) });
		});

		It("gives a Carrying order's unserved destination", [this]()
		{
			ExpectStops(TEXT("carrying"), { MakeCarryingOrder(PlanetA, PlanetB) }, { PlanetStop(PlanetB) });
		});

		It("gives an Offered GateShot order's pickup planet", [this]()
		{
			ExpectStops(TEXT("offered gate shot"), { MakeOrder(PlanetA, PlanetB, EDestinationKind::GateShot) }, { PlanetStop(PlanetA) });
		});

		It("gives the shooting gate for a Carrying order's unserved GateShot destination", [this]()
		{
			ExpectStops(TEXT("carrying gate shot"), { MakeCarryingOrder(PlanetA, PlanetB, EDestinationKind::GateShot) }, { GateStop(PlanetB) });
		});

		It("gives a dual-route order's pickup before loading and both routes while held", [this]()
		{
			UDeliveryOrder* Order = MakeOrder(PlanetA, PlanetB, EDestinationKind::ShipArrivalOrGateShot);
			ExpectStops(TEXT("offered"), { Order }, { PlanetStop(PlanetA) });
			Order->TryPickUp();
			ExpectStops(TEXT("carrying"), { Order }, { PlanetStop(PlanetB), GateStop(PlanetB) });
			ExpectStops(TEXT("in flight"), { Order }, {}, { Order->GetId() });
			Order->TryReturnToOffered();
			ExpectStops(TEXT("reoffered"), { Order }, { PlanetStop(PlanetA) });
		});

		It("gives no stop for an order whose cargo is in flight", [this]()
		{
			const TArray<TObjectPtr<UDeliveryOrder>> Orders = {
				MakeCarryingOrder(PlanetA, PlanetB, EDestinationKind::GateShot, 1),
				MakeOrder(PlanetC, PlanetD, EDestinationKind::ShipArrival, 2)
			};
			ExpectStops(TEXT("in flight"), Orders, { PlanetStop(PlanetC) }, { FOrderId{ 1 } });
		});

		It("skips a Carrying order's served destination", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder(PlanetA, PlanetB);
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, PlanetB);
			ExpectStops(TEXT("served"), { Order }, {});
		});

		It("gives the stops of every order in board order", [this]()
		{
			ExpectStops(TEXT("mixed"), { MakeOrder(PlanetA, PlanetB), MakeCarryingOrder(PlanetC, PlanetD) },
				{ PlanetStop(PlanetA), PlanetStop(PlanetD) });
		});
	});

	Describe("ClosestLocation", [this]()
	{
		It("has no result for an empty list", [this]()
		{
			TestFalse(TEXT("unset"), DestinationGuide::ClosestLocation(FVector::ZeroVector, {}).IsSet());
		});

		It("picks the only location", [this]()
		{
			const TOptional<FVector> Closest = DestinationGuide::ClosestLocation(FVector::ZeroVector, { FVector(500.0, 0.0, 0.0) });
			TestTrue(TEXT("set"), Closest.IsSet() && Closest->Equals(FVector(500.0, 0.0, 0.0)));
		});

		It("picks the nearest of several locations, wherever it lies in the list", [this]()
		{
			const FVector From(100.0, 100.0, 0.0);
			const TArray<FVector> Locations = { FVector(1000.0, 0.0, 0.0), FVector(100.0, 300.0, 0.0), FVector(-2000.0, 0.0, 500.0) };
			const TOptional<FVector> Closest = DestinationGuide::ClosestLocation(From, Locations);
			TestTrue(TEXT("nearest"), Closest.IsSet() && Closest->Equals(FVector(100.0, 300.0, 0.0)));
		});
	});
}

#endif
