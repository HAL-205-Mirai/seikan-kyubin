#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderStrategySpec, "SKKB.Delivery.OrderStrategy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	URandomPlanetPairStrategy* Strategy = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;
	UGateShotStrategy* GateStrategy = nullptr;
	UStellarSystemDefinition* HomeSystem = nullptr;
	UStellarSystemDefinition* FarSystem = nullptr;
	FOrderCandidates GateCandidates;

	const TArray<FDeliveryPlaceRef> Places = {
		DeliveryTest::MakePlace(TEXT("PlanetA")),
		DeliveryTest::MakePlace(TEXT("PlanetB")),
		DeliveryTest::MakePlace(TEXT("PlanetC")),
		DeliveryTest::MakePlace(TEXT("PlanetD"))
	};

	FOrderCandidates AllowedOnly(TConstArrayView<FDeliveryPlaceRef> Allowed) const
	{
		FOrderCandidates Candidates;
		Candidates.Allowed = TArray<FDeliveryPlaceRef>(Allowed);
		Candidates.All = Candidates.Allowed;
		return Candidates;
	}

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
				const TOptional<FOrderDraft> Draft = Strategy->MakeOrder(AllowedOnly(Places), Stream);
				if (!TestTrue(TEXT("draft"), Draft.IsSet()))
				{
					return;
				}
				TestTrue(TEXT("distinct"), Draft->PickupPlace != Draft->Destination.Place);
				TestTrue(TEXT("pickup is a candidate"), Places.Contains(Draft->PickupPlace));
				TestTrue(TEXT("destination is a candidate"), Places.Contains(Draft->Destination.Place));
			}
		});

		It("makes no order from fewer than two candidates", [this]()
		{
			FRandomStream Stream(1234);
			TestFalse(TEXT("zero"), Strategy->MakeOrder(AllowedOnly({}), Stream).IsSet());
			TestFalse(TEXT("one"), Strategy->MakeOrder(AllowedOnly(MakeArrayView(Places).Left(1)), Stream).IsSet());
		});

		It("never chooses a planet outside the allowed candidates", [this]()
		{
			FRandomStream Stream(1234);
			FOrderCandidates Candidates = AllowedOnly(MakeArrayView(Places).Left(2));
			Candidates.All = Places;
			for (int32 Trial = 0; Trial < 20; ++Trial)
			{
				const TOptional<FOrderDraft> Draft = Strategy->MakeOrder(Candidates, Stream);
				if (!TestTrue(TEXT("draft"), Draft.IsSet()))
				{
					return;
				}
				TestTrue(TEXT("allowed pickup"), Candidates.Allowed.Contains(Draft->PickupPlace));
				TestTrue(TEXT("allowed destination"), Candidates.Allowed.Contains(Draft->Destination.Place));
			}
		});

		It("makes the same order from the same seed", [this]()
		{
			FRandomStream First(77);
			FRandomStream Second(77);
			const TOptional<FOrderDraft> A = Strategy->MakeOrder(AllowedOnly(Places), First);
			const TOptional<FOrderDraft> B = Strategy->MakeOrder(AllowedOnly(Places), Second);
			if (TestTrue(TEXT("both set"), A.IsSet() && B.IsSet()))
			{
				TestTrue(TEXT("same pickup"), A->PickupPlace == B->PickupPlace);
				TestTrue(TEXT("same destination"), A->Destination.Place == B->Destination.Place);
			}
		});

		It("carries its cargo type and an unserved ShipArrival destination", [this]()
		{
			FRandomStream Stream(1234);
			const TOptional<FOrderDraft> Draft = Strategy->MakeOrder(AllowedOnly(Places), Stream);
			if (TestTrue(TEXT("draft"), Draft.IsSet()))
			{
				TestTrue(TEXT("cargo type"), Draft->CargoType == CargoType);
				TestEqual(TEXT("kind"), static_cast<int32>(Draft->Destination.Kind), static_cast<int32>(EDestinationKind::ShipArrival));
				TestFalse(TEXT("unserved"), Draft->Destination.bServed);
			}
		});
	});

	Describe("GateShot", [this]()
	{
		BeforeEach([this]()
		{
			HomeSystem = NewObject<UStellarSystemDefinition>(GetTransientPackage());
			FarSystem = NewObject<UStellarSystemDefinition>(GetTransientPackage());
			GateStrategy = NewObject<UGateShotStrategy>(GetTransientPackage());
			GateStrategy->CargoType = CargoType;
			GateStrategy->PickupSystem = HomeSystem;
			GateCandidates = {};
			GateCandidates.Allowed = {
				{ HomeSystem->GetFName(), TEXT("Home1") },
				{ HomeSystem->GetFName(), TEXT("Home2") },
				{ TEXT("DA_StellarSystem_Near"), TEXT("Near1") }
			};
			GateCandidates.All = GateCandidates.Allowed;
			GateCandidates.All.Add({ FarSystem->GetFName(), TEXT("Far1") });
			GateCandidates.bHasShootingGate = true;
		});

		AfterEach([this]()
		{
			GateStrategy = nullptr;
			HomeSystem = nullptr;
			FarSystem = nullptr;
		});

		It("picks up in PickupSystem and shoots to another system, allowed or not", [this]()
		{
			FRandomStream Stream(1234);
			bool bReachedOutsideAllowed = false;
			for (int32 Trial = 0; Trial < 50; ++Trial)
			{
				const TOptional<FOrderDraft> Draft = GateStrategy->MakeOrder(GateCandidates, Stream);
				if (!TestTrue(TEXT("draft"), Draft.IsSet()))
				{
					return;
				}
				TestEqual(TEXT("pickup system"), Draft->PickupPlace.SystemId, HomeSystem->GetFName());
				TestTrue(TEXT("pickup is allowed"), GateCandidates.Allowed.Contains(Draft->PickupPlace));
				TestTrue(TEXT("target system differs"), Draft->Destination.Place.SystemId != Draft->PickupPlace.SystemId);
				TestTrue(TEXT("target is a capturable planet"), GateCandidates.All.Contains(Draft->Destination.Place));
				TestEqual(TEXT("kind"), static_cast<int32>(Draft->Destination.Kind), static_cast<int32>(EDestinationKind::GateShot));
				TestTrue(TEXT("cargo type"), Draft->CargoType == CargoType);
				bReachedOutsideAllowed |= !GateCandidates.Allowed.Contains(Draft->Destination.Place);
			}
			TestTrue(TEXT("a target outside the allowed systems was chosen"), bReachedOutsideAllowed);
		});

		It("makes no order without a shooting gate", [this]()
		{
			FRandomStream Stream(1234);
			GateCandidates.bHasShootingGate = false;
			TestFalse(TEXT("draft"), GateStrategy->MakeOrder(GateCandidates, Stream).IsSet());
		});

		It("makes no order when PickupSystem is not allowed or unset", [this]()
		{
			FRandomStream Stream(1234);
			GateStrategy->PickupSystem = FarSystem;
			TestFalse(TEXT("pickup system only in All"), GateStrategy->MakeOrder(GateCandidates, Stream).IsSet());
			GateStrategy->PickupSystem = nullptr;
			TestFalse(TEXT("no pickup system"), GateStrategy->MakeOrder(GateCandidates, Stream).IsSet());
		});

		It("makes no order when every capturable planet is in the pickup's system", [this]()
		{
			FRandomStream Stream(1234);
			GateCandidates.Allowed.SetNum(2);
			GateCandidates.All = GateCandidates.Allowed;
			TestFalse(TEXT("draft"), GateStrategy->MakeOrder(GateCandidates, Stream).IsSet());
		});
	});
}

#endif
