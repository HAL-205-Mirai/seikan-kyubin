#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "Delivery/Presentation/DestinationGuideWorld.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDestinationGuideSpec, "SKKB.Delivery.DestinationGuide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FDeliveryPlaceRef PlanetA{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") };
	const FDeliveryPlaceRef PlanetB{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetB") };
	const FDeliveryPlaceRef PlanetC{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetC") };
	const FDeliveryPlaceRef PlanetD{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetD") };

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	TArray<TObjectPtr<USKKBExpresswayTuning>> Tunings;

	/** Expects both spawned expressways, with bRidden set on exactly those whose GateA is in RiddenGateAs. */
	void ExpectRidden(const TCHAR* What, const TArray<FVector>& RiddenGateAs)
	{
		const TArray<DestinationGuide::FExpresswayEnds> Expressways = DestinationGuide::CollectExpressways(*World, *Ship);
		TestEqual(*FString::Printf(TEXT("%s: expressways"), What), Expressways.Num(), 2);
		for (const DestinationGuide::FExpresswayEnds& Expressway : Expressways)
		{
			TestEqual(*FString::Printf(TEXT("%s: ridden at %s"), What, *Expressway.GateA.ToString()),
				Expressway.bRidden, RiddenGateAs.ContainsByPredicate([&Expressway](const FVector& GateA) { return GateA.Equals(Expressway.GateA); }));
		}
	}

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

		It("gives no stop while the carried order's cargo is in flight, not even the offered pickups", [this]()
		{
			const TArray<TObjectPtr<UDeliveryOrder>> Orders = {
				MakeCarryingOrder(PlanetA, PlanetB, EDestinationKind::GateShot, 1),
				MakeOrder(PlanetC, PlanetD, EDestinationKind::ShipArrival, 2)
			};
			ExpectStops(TEXT("in flight"), Orders, {}, { FOrderId{ 1 } });
		});

		It("skips a Carrying order's served destination", [this]()
		{
			UDeliveryOrder* Order = MakeCarryingOrder(PlanetA, PlanetB);
			Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, PlanetB);
			ExpectStops(TEXT("served"), { Order }, {});
		});

		It("gives every offered pickup in board order while nothing is carried", [this]()
		{
			ExpectStops(TEXT("offered"), { MakeOrder(PlanetA, PlanetB, EDestinationKind::ShipArrival, 1), MakeOrder(PlanetC, PlanetD, EDestinationKind::ShipArrival, 2) },
				{ PlanetStop(PlanetA), PlanetStop(PlanetC) });
		});

		It("hides the offered pickups while an order is carried", [this]()
		{
			ExpectStops(TEXT("mixed"), { MakeOrder(PlanetA, PlanetB, EDestinationKind::ShipArrival, 1), MakeCarryingOrder(PlanetC, PlanetD, EDestinationKind::ShipArrival, 2) },
				{ PlanetStop(PlanetD) });
		});

		It("gives a carried seed order no stop until its rule can deliver", [this]()
		{
			UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			USeedRule* Template = NewObject<USeedRule>(SeedCargo);
			Template->RequiredCargoCount = 2;
			SeedCargo->RuleTemplate = Template;
			FDeliveryDestination Destination;
			Destination.Place = PlanetB;
			UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
			Order->Initialize(FOrderId{ 1 }, SeedCargo, PlanetA, Destination);
			Order->TryPickUp();
			ExpectStops(TEXT("seed not met"), { Order }, {});
			Order->GetRule()->NotifyCargoReceived();
			ExpectStops(TEXT("seed one short"), { Order }, {});
			Order->GetRule()->NotifyCargoReceived();
			ExpectStops(TEXT("seed met"), { Order }, { PlanetStop(PlanetB) });
		});
	});

	Describe("ChooseTarget", [this]()
	{
		/** One planet stop per location, named Planet0, Planet1, ... in list order. */
		const auto PlanetStops = [](TConstArrayView<FVector> Locations)
		{
			TArray<DestinationGuide::FStopLocation> Candidates;
			for (int32 Index = 0; Index < Locations.Num(); ++Index)
			{
				DestinationGuide::FStop Stop;
				Stop.Place = { TEXT("DA_StellarSystem_Test"), *FString::Printf(TEXT("Planet%d"), Index) };
				Candidates.Add({ Stop, Locations[Index] });
			}
			return Candidates;
		};
		const auto WaypointIs = [](const TOptional<DestinationGuide::FTarget>& Target, const FVector& Expected)
		{
			return Target.IsSet() && Target->FirstWaypoint.Equals(Expected);
		};

		It("has no result without a candidate", [this]()
		{
			TestFalse(TEXT("unset"), DestinationGuide::ChooseTarget(FVector::ZeroVector, {}, {}).IsSet());
		});

		It("picks the nearest candidate without an expressway, wherever it lies in the list", [this, PlanetStops, WaypointIs]()
		{
			const FVector From(100.0, 100.0, 0.0);
			const TOptional<DestinationGuide::FTarget> Target = DestinationGuide::ChooseTarget(From,
				PlanetStops({ FVector(1000.0, 0.0, 0.0), FVector(100.0, 300.0, 0.0), FVector(-2000.0, 0.0, 500.0) }), {});
			TestTrue(TEXT("nearest"), WaypointIs(Target, FVector(100.0, 300.0, 0.0)));
			TestTrue(TEXT("its stop"), Target.IsSet() && Target->Stop.Place.PlanetId == TEXT("Planet1"));
		});

		It("points at the entrance of an expressway whose ride shortens the trip, from either end", [this, PlanetStops, WaypointIs]()
		{
			const DestinationGuide::FExpresswayEnds Expressway{ FVector(1000.0, 0.0, 0.0), FVector(100000.0, 0.0, 0.0) };
			TestTrue(TEXT("gate A"), WaypointIs(DestinationGuide::ChooseTarget(FVector::ZeroVector, PlanetStops({ FVector(101000.0, 0.0, 0.0) }), { Expressway }), Expressway.GateA));
			TestTrue(TEXT("gate B"), WaypointIs(DestinationGuide::ChooseTarget(FVector(101000.0, 0.0, 0.0), PlanetStops({ FVector::ZeroVector }), { Expressway }), Expressway.GateB));
		});

		It("points straight at the candidate when the expressway is the longer trip", [this, PlanetStops, WaypointIs]()
		{
			const DestinationGuide::FExpresswayEnds Expressway{ FVector(-5000.0, 0.0, 0.0), FVector(100000.0, 0.0, 0.0) };
			TestTrue(TEXT("destination"), WaypointIs(DestinationGuide::ChooseTarget(FVector::ZeroVector, PlanetStops({ FVector(3000.0, 0.0, 0.0) }), { Expressway }), FVector(3000.0, 0.0, 0.0)));
		});

		It("picks the candidate with the shortest trip, counting the ride", [this, PlanetStops, WaypointIs]()
		{
			const DestinationGuide::FExpresswayEnds Expressway{ FVector(1000.0, 0.0, 0.0), FVector(100000.0, 0.0, 0.0) };
			const TOptional<DestinationGuide::FTarget> Target = DestinationGuide::ChooseTarget(FVector::ZeroVector,
				PlanetStops({ FVector(0.0, 20000.0, 0.0), FVector(100500.0, 0.0, 0.0) }), { Expressway });
			TestTrue(TEXT("expressway trip is shorter"), WaypointIs(Target, Expressway.GateA));
			TestTrue(TEXT("the far planet's stop"), Target.IsSet() && Target->Stop.Place.PlanetId == TEXT("Planet1"));
		});

		It("names the same stop for each gate of a shooting gate stop", [this]()
		{
			const DestinationGuide::FStop GateStop{ DestinationGuide::EStopKind::ShootingGate, PlanetB };
			const DestinationGuide::FStop PlanetStop{ DestinationGuide::EStopKind::Planet, PlanetA };
			const TArray<DestinationGuide::FStopLocation> Candidates = {
				{ PlanetStop, FVector(5000.0, 0.0, 0.0) }, { GateStop, FVector(-1000.0, 0.0, 0.0) }, { GateStop, FVector(0.0, 800.0, 0.0) } };
			const TOptional<DestinationGuide::FTarget> Near = DestinationGuide::ChooseTarget(FVector::ZeroVector, Candidates, {});
			TestTrue(TEXT("nearer gate"), Near.IsSet() && Near->Stop == GateStop && Near->FirstWaypoint.Equals(FVector(0.0, 800.0, 0.0)));
			const TOptional<DestinationGuide::FTarget> Other = DestinationGuide::ChooseTarget(FVector(-900.0, 0.0, 0.0), Candidates, {});
			TestTrue(TEXT("other gate, same stop"), Other.IsSet() && Other->Stop == GateStop && Other->FirstWaypoint.Equals(FVector(-1000.0, 0.0, 0.0)));
			const TOptional<DestinationGuide::FTarget> Planet = DestinationGuide::ChooseTarget(FVector(4000.0, 0.0, 0.0), Candidates, {});
			TestTrue(TEXT("planet stop"), Planet.IsSet() && Planet->Stop == PlanetStop);
		});

		It("does not point back at the entrance of the expressway the ship rides", [this, PlanetStops, WaypointIs]()
		{
			DestinationGuide::FExpresswayEnds Expressway{ FVector::ZeroVector, FVector(10000.0, 0.0, 0.0) };
			Expressway.bRidden = true;
			const FVector Stop(11000.0, 0.0, 0.0);
			TestTrue(TEXT("the stop, not gate A"), WaypointIs(DestinationGuide::ChooseTarget(FVector(2000.0, 0.0, 0.0), PlanetStops({ Stop }), { Expressway }), Stop));
		});
	});

	Describe("CollectExpressways", [this]()
	{
		BeforeEach([this]()
		{
			World = SKKBExpresswayTest::CreateWorld();
			Ship = SKKBExpresswayTest::SpawnShip(World);
			if (!TestNotNull(TEXT("ship"), Ship))
			{
				return;
			}
			Ship->DispatchBeginPlay();
			USKKBExpresswayTuning* Tuning = SKKBExpresswayTest::MakeTuning(GetTransientPackage(), Tunings);
			SKKBExpresswayTest::SpawnExpressway(World, FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
			SKKBExpresswayTest::SpawnExpressway(World, FVector(0.0, 500000.0, 0.0), FVector(200000.0, 500000.0, 0.0), Tuning);
		});

		AfterEach([this]()
		{
			if (World)
			{
				World->DestroyWorld(false);
				World = nullptr;
			}
			Ship = nullptr;
			Tunings.Reset();
		});

		It("marks no expressway while the ship rides none", [this]()
		{
			ExpectRidden(TEXT("free"), {});
		});

		It("marks only the expressway the ship rides", [this]()
		{
			USKKBExpresswayRiderComponent* Rider = SKKBExpresswayTest::GetRider(Ship);
			if (!TestNotNull(TEXT("rider"), Rider))
			{
				return;
			}
			Rider->StepRide(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
			if (TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding))
			{
				ExpectRidden(TEXT("riding the first"), { FVector::ZeroVector });
			}
		});
	});
}

#endif
