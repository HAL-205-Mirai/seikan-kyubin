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

	UDeliveryOrder* MakeOrder(const FDeliveryPlaceRef& Pickup, const FDeliveryPlaceRef& Dropoff) const
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::ShipArrival;
		Destination.Place = Dropoff;
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Order->Initialize(FOrderId{ 1 }, nullptr, Pickup, Destination);
		return Order;
	}

	UDeliveryOrder* MakeCarryingOrder(const FDeliveryPlaceRef& Pickup, const FDeliveryPlaceRef& Dropoff) const
	{
		UDeliveryOrder* Order = MakeOrder(Pickup, Dropoff);
		Order->TryPickUp();
		return Order;
	}

	void ExpectStops(const TCHAR* What, const TArray<TObjectPtr<UDeliveryOrder>>& Orders, const TArray<FDeliveryPlaceRef>& Expected)
	{
		const TArray<FDeliveryPlaceRef> Stops = DestinationGuide::CurrentStops(Orders);
		if (TestEqual(*FString::Printf(TEXT("%s: count"), What), Stops.Num(), Expected.Num()))
		{
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("%s: stop %d is %s"), What, Index, *Expected[Index].PlanetId.ToString()), Stops[Index] == Expected[Index]);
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
			ExpectStops(TEXT("offered"), { MakeOrder(PlanetA, PlanetB) }, { PlanetA });
		});

		It("gives a Carrying order's unserved destination", [this]()
		{
			ExpectStops(TEXT("carrying"), { MakeCarryingOrder(PlanetA, PlanetB) }, { PlanetB });
		});

		It("skips a Carrying order's served destination", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder(PlanetA, PlanetB);
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, PlanetB);
			ExpectStops(TEXT("served"), { Order }, {});
		});

		It("gives the stops of every order in board order", [this]()
		{
			ExpectStops(TEXT("mixed"), { MakeOrder(PlanetA, PlanetB), MakeCarryingOrder(PlanetC, PlanetD) }, { PlanetA, PlanetD });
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
