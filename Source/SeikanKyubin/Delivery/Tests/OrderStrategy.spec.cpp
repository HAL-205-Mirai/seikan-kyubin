#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderStrategySpec, "SKKB.Delivery.OrderStrategy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UCargoTypeDefinition* CargoType = nullptr;
	URandomPlanetPairStrategy* PairStrategy = nullptr;
	UGateShotStrategy* GateStrategy = nullptr;
	FOrderCandidates Candidates;

	const FName HomeId = TEXT("DA_StellarSystem_Home");
	const FName DenseId = TEXT("DA_StellarSystem_Dense");

	/** Home has Home1-Home3, all free to pick up; Dense has Dense1-Dense2. */
	static FOrderCandidates MakeCandidates(FName HomeSystemId, FName OtherSystemId)
	{
		FOrderCandidates Made;
		Made.PickupSystemId = HomeSystemId;
		Made.Pickups = { { HomeSystemId, TEXT("Home1") }, { HomeSystemId, TEXT("Home2") }, { HomeSystemId, TEXT("Home3") } };
		Made.All = Made.Pickups;
		Made.All.Append({ { OtherSystemId, TEXT("Dense1") }, { OtherSystemId, TEXT("Dense2") } });
		return Made;
	}

	void ExpectDrafts(const UOrderStrategy& Strategy, TFunctionRef<void(const FOrderDraft&)> Check)
	{
		FRandomStream Stream(1234);
		for (int32 Trial = 0; Trial < 50; ++Trial)
		{
			const TOptional<FOrderDraft> Draft = Strategy.MakeOrder(Candidates, Stream);
			if (!TestTrue(TEXT("draft"), Draft.IsSet()))
			{
				return;
			}
			TestTrue(TEXT("pickup is a free pickup"), Candidates.Pickups.Contains(Draft->PickupPlace));
			TestTrue(TEXT("distinct places"), Draft->PickupPlace != Draft->Destination.Place);
			TestTrue(TEXT("destination is a capturable planet"), Candidates.All.Contains(Draft->Destination.Place));
			TestTrue(TEXT("cargo type"), Draft->CargoType == CargoType);
			TestFalse(TEXT("unserved"), Draft->Destination.bServed);
			Check(*Draft);
		}
	}

END_DEFINE_SPEC(FOrderStrategySpec)

void FOrderStrategySpec::Define()
{
	BeforeEach([this]()
	{
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		PairStrategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		PairStrategy->CargoType = CargoType;
		GateStrategy = NewObject<UGateShotStrategy>(GetTransientPackage());
		GateStrategy->CargoType = CargoType;
		Candidates = MakeCandidates(HomeId, DenseId);
	});

	AfterEach([this]()
	{
		CargoType = nullptr;
		PairStrategy = nullptr;
		GateStrategy = nullptr;
	});

	Describe("RandomPlanetPair", [this]()
	{
		It("delivers within the pickup's system on the ship's arrival when Scope is SameSystem", [this]()
		{
			PairStrategy->Scope = EPlanetPairScope::SameSystem;
			ExpectDrafts(*PairStrategy, [this](const FOrderDraft& Draft)
			{
				TestEqual(TEXT("destination system"), Draft.Destination.Place.SystemId, HomeId);
				TestEqual(TEXT("kind"), Draft.Destination.Kind, EDestinationKind::ShipArrival);
			});
		});

		It("delivers to another system on the ship's arrival when Scope is OtherSystem", [this]()
		{
			PairStrategy->Scope = EPlanetPairScope::OtherSystem;
			ExpectDrafts(*PairStrategy, [this](const FOrderDraft& Draft)
			{
				TestEqual(TEXT("destination system"), Draft.Destination.Place.SystemId, DenseId);
				TestEqual(TEXT("kind"), Draft.Destination.Kind, EDestinationKind::ShipArrival);
			});
		});

		It("may deliver to a planet whose pickup is taken by another order", [this]()
		{
			Candidates.Pickups.SetNum(1);
			PairStrategy->Scope = EPlanetPairScope::SameSystem;
			ExpectDrafts(*PairStrategy, [](const FOrderDraft&) {});
		});

		It("makes no order without a free pickup or a target of its scope", [this]()
		{
			FRandomStream Stream(1234);
			FOrderCandidates NoPickup = Candidates;
			NoPickup.Pickups.Reset();
			TestFalse(TEXT("no free pickup"), PairStrategy->MakeOrder(NoPickup, Stream).IsSet());

			FOrderCandidates LonePlanet;
			LonePlanet.PickupSystemId = HomeId;
			LonePlanet.Pickups = { { HomeId, TEXT("Home1") } };
			LonePlanet.All = LonePlanet.Pickups;
			PairStrategy->Scope = EPlanetPairScope::SameSystem;
			TestFalse(TEXT("one planet in the system"), PairStrategy->MakeOrder(LonePlanet, Stream).IsSet());
			PairStrategy->Scope = EPlanetPairScope::OtherSystem;
			TestFalse(TEXT("no other system"), PairStrategy->MakeOrder(LonePlanet, Stream).IsSet());
		});

		It("makes the same order from the same seed", [this]()
		{
			FRandomStream First(77);
			FRandomStream Second(77);
			const TOptional<FOrderDraft> A = PairStrategy->MakeOrder(Candidates, First);
			const TOptional<FOrderDraft> B = PairStrategy->MakeOrder(Candidates, Second);
			if (TestTrue(TEXT("both set"), A.IsSet() && B.IsSet()))
			{
				TestTrue(TEXT("same pickup"), A->PickupPlace == B->PickupPlace);
				TestTrue(TEXT("same destination"), A->Destination.Place == B->Destination.Place);
			}
		});
	});

	Describe("GateShot", [this]()
	{
		BeforeEach([this]()
		{
			Candidates.bHasShootingGate = true;
		});

		It("delivers to another system by the ship or a shooting gate", [this]()
		{
			ExpectDrafts(*GateStrategy, [this](const FOrderDraft& Draft)
			{
				TestEqual(TEXT("pickup system"), Draft.PickupPlace.SystemId, HomeId);
				TestEqual(TEXT("destination system"), Draft.Destination.Place.SystemId, DenseId);
				TestEqual(TEXT("kind"), Draft.Destination.Kind, EDestinationKind::ShipArrivalOrGateShot);
			});
		});

		It("makes no order without a shooting gate", [this]()
		{
			FRandomStream Stream(1234);
			Candidates.bHasShootingGate = false;
			TestFalse(TEXT("draft"), GateStrategy->MakeOrder(Candidates, Stream).IsSet());
		});

		It("makes no order when every capturable planet is in the pickup's system", [this]()
		{
			FRandomStream Stream(1234);
			Candidates.All = Candidates.Pickups;
			TestFalse(TEXT("draft"), GateStrategy->MakeOrder(Candidates, Stream).IsSet());
		});
	});
}

#endif
