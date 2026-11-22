#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliveryOrderSpec, "SKKB.Delivery.Order",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FDeliveryPlaceRef PickupPlace{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") };
	const FDeliveryPlaceRef DropoffPlace{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetB") };

	UDeliveryOrder* MakeOrder(const UCargoTypeDefinition* CargoType = nullptr) const
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::ShipArrival;
		Destination.Place = DropoffPlace;
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Order->Initialize(FOrderId{ 7 }, CargoType, PickupPlace, Destination);
		return Order;
	}

	UDeliveryOrder* MakeCarryingOrder() const
	{
		UDeliveryOrder* Order = MakeOrder();
		Order->TryPickUp();
		return Order;
	}

	void ExpectState(const TCHAR* What, const UDeliveryOrder& Order, EOrderState Expected)
	{
		TestEqual(What, static_cast<int32>(Order.GetState()), static_cast<int32>(Expected));
	}

	void ExpectServed(const TCHAR* What, const UDeliveryOrder& Order, bool bExpected)
	{
		TestEqual(What, Order.GetDestinations()[0].bServed, bExpected);
	}

END_DEFINE_SPEC(FDeliveryOrderSpec)

void FDeliveryOrderSpec::Define()
{
	Describe("legal transitions", [this]()
	{
		It("starts Offered with its places and one unserved ShipArrival destination", [this]()
		{
			const UDeliveryOrder* Order = MakeOrder();
			ExpectState(TEXT("state"), *Order, EOrderState::Offered);
			TestEqual(TEXT("id"), Order->GetId().Value, 7);
			TestTrue(TEXT("pickup place"), Order->GetPickupPlace() == PickupPlace);
			if (TestEqual(TEXT("destinations"), Order->GetDestinations().Num(), 1))
			{
				TestTrue(TEXT("destination place"), Order->GetDestinations()[0].Place == DropoffPlace);
				ExpectServed(TEXT("served"), *Order, false);
			}
		});

		It("reports the cargo type it was initialized with", [this]()
		{
			const UCargoTypeDefinition* CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			TestTrue(TEXT("cargo type"), MakeOrder(CargoType)->GetCargoType() == CargoType);
			TestNull(TEXT("no cargo type"), MakeOrder()->GetCargoType());
		});

		It("picks up an Offered order", [this]()
		{
			UDeliveryOrder* Order = MakeOrder();
			TestTrue(TEXT("picked up"), Order->TryPickUp());
			ExpectState(TEXT("state"), *Order, EOrderState::Carrying);
		});

		It("returns a Carrying order to Offered", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			TestTrue(TEXT("returned"), Order->TryReturnToOffered());
			ExpectState(TEXT("state"), *Order, EOrderState::Offered);
			TestTrue(TEXT("same pickup place"), Order->GetPickupPlace() == PickupPlace);
		});

		It("serves the matching destination of a Carrying order", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			TestTrue(TEXT("unserved before"), Order->HasUnservedDestination(EDestinationKind::ShipArrival, DropoffPlace));
			TestTrue(TEXT("served"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace));
			ExpectServed(TEXT("flag"), *Order, true);
			TestFalse(TEXT("unserved after"), Order->HasUnservedDestination(EDestinationKind::ShipArrival, DropoffPlace));
			ExpectState(TEXT("state"), *Order, EOrderState::Carrying);
		});

		It("completes a Carrying order once every destination is served", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace);
			TestTrue(TEXT("all served"), Order->AreAllDestinationsServed());
			TestTrue(TEXT("completed"), Order->TryComplete());
			ExpectState(TEXT("state"), *Order, EOrderState::Completed);
		});
	});

	Describe("illegal transitions", [this]()
	{
		It("refuses to pick up a Carrying order", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			TestFalse(TEXT("picked up"), Order->TryPickUp());
			ExpectState(TEXT("state"), *Order, EOrderState::Carrying);
		});

		It("refuses to return an Offered order", [this]()
		{
			UDeliveryOrder* Order = MakeOrder();
			TestFalse(TEXT("returned"), Order->TryReturnToOffered());
			ExpectState(TEXT("state"), *Order, EOrderState::Offered);
		});

		It("refuses to serve a destination of an Offered order", [this]()
		{
			UDeliveryOrder* Order = MakeOrder();
			TestFalse(TEXT("served"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace));
			ExpectServed(TEXT("flag"), *Order, false);
			ExpectState(TEXT("state"), *Order, EOrderState::Offered);
		});

		It("refuses to serve a place that is not a destination", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			TestFalse(TEXT("pickup place"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, PickupPlace));
			TestFalse(TEXT("other system"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival,
				FDeliveryPlaceRef{ TEXT("DA_StellarSystem_Other"), DropoffPlace.PlanetId }));
			ExpectServed(TEXT("flag"), *Order, false);
			ExpectState(TEXT("state"), *Order, EOrderState::Carrying);
		});

		It("refuses to serve a destination twice", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace);
			TestFalse(TEXT("second"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace));
			ExpectServed(TEXT("flag"), *Order, true);
		});

		It("refuses to complete while a destination is unserved", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			TestFalse(TEXT("completed"), Order->TryComplete());
			ExpectState(TEXT("state"), *Order, EOrderState::Carrying);
		});

		It("refuses to complete an Offered order", [this]()
		{
			UDeliveryOrder* Order = MakeOrder();
			TestFalse(TEXT("completed"), Order->TryComplete());
			ExpectState(TEXT("state"), *Order, EOrderState::Offered);
		});

		It("refuses every transition once Completed", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder();
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace);
			Order->TryComplete();
			TestFalse(TEXT("pick up"), Order->TryPickUp());
			TestFalse(TEXT("return"), Order->TryReturnToOffered());
			TestFalse(TEXT("serve"), Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, DropoffPlace));
			TestFalse(TEXT("complete"), Order->TryComplete());
			ExpectState(TEXT("state"), *Order, EOrderState::Completed);
		});
	});
}

#endif
