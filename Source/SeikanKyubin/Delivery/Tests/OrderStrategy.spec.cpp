#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderStrategySpec, "SKKB.Delivery.OrderStrategy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	URandomPlanetPairStrategy* Strategy = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;

	const TArray<FDeliveryPlaceRef> Candidates = {
		DeliveryTest::MakePlace(TEXT("PlanetA")),
		DeliveryTest::MakePlace(TEXT("PlanetB")),
		DeliveryTest::MakePlace(TEXT("PlanetC")),
		DeliveryTest::MakePlace(TEXT("PlanetD"))
	};

END_DEFINE_SPEC(FOrderStrategySpec)

void FOrderStrategySpec::Define()
{
	BeforeEach([this]()
	{
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		Strategy->CargoType = CargoType;
	});

	AfterEach([this]()
	{
		Strategy = nullptr;
		CargoType = nullptr;
	});

	Describe("RandomPlanetPair", [this]()
	{
		It("makes an order between two distinct candidates", [this]()
		{
			FRandomStream Stream(1234);
			for (int32 Trial = 0; Trial < 50; ++Trial)
			{
				const TOptional<FOrderDraft> Draft = Strategy->MakeOrder(Candidates, Stream);
				if (!TestTrue(TEXT("draft"), Draft.IsSet()))
				{
					return;
				}
				TestTrue(TEXT("distinct"), Draft->PickupPlace != Draft->Destination.Place);
				TestTrue(TEXT("pickup is a candidate"), Candidates.Contains(Draft->PickupPlace));
				TestTrue(TEXT("destination is a candidate"), Candidates.Contains(Draft->Destination.Place));
			}
		});

		It("makes no order from fewer than two candidates", [this]()
		{
			FRandomStream Stream(1234);
			TestFalse(TEXT("zero"), Strategy->MakeOrder({}, Stream).IsSet());
			TestFalse(TEXT("one"), Strategy->MakeOrder(MakeArrayView(Candidates).Left(1), Stream).IsSet());
		});

		It("makes the same order from the same seed", [this]()
		{
			FRandomStream First(77);
			FRandomStream Second(77);
			const TOptional<FOrderDraft> A = Strategy->MakeOrder(Candidates, First);
			const TOptional<FOrderDraft> B = Strategy->MakeOrder(Candidates, Second);
			if (TestTrue(TEXT("both set"), A.IsSet() && B.IsSet()))
			{
				TestTrue(TEXT("same pickup"), A->PickupPlace == B->PickupPlace);
				TestTrue(TEXT("same destination"), A->Destination.Place == B->Destination.Place);
			}
		});

		It("carries its cargo type and an unserved ShipArrival destination", [this]()
		{
			FRandomStream Stream(1234);
			const TOptional<FOrderDraft> Draft = Strategy->MakeOrder(Candidates, Stream);
			if (TestTrue(TEXT("draft"), Draft.IsSet()))
			{
				TestTrue(TEXT("cargo type"), Draft->CargoType == CargoType);
				TestEqual(TEXT("kind"), static_cast<int32>(Draft->Destination.Kind), static_cast<int32>(EDestinationKind::ShipArrival));
				TestFalse(TEXT("unserved"), Draft->Destination.bServed);
			}
		});
	});
}

#endif
