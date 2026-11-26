#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderDirectorSpec, "SKKB.Delivery.OrderDirector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	UOrderDirectorComponent* Director = nullptr;
	UOrderDirectorConfig* Config = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;
	UStellarSystemDefinition* HomeSystem = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;

	UStellarSystemDefinition* MakeDefinition(int32 PlanetCount) const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(GetTransientPackage());
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			FPlanetDefinition& Planet = Definition->Planets.AddDefaulted_GetRef();
			Planet.PlanetClass = APlanet::StaticClass();
			Planet.InitialPhaseDeg = Index * 90.f;
		}
		Definition->AssignMissingIds();
		return Definition;
	}

	// The system builds its planets from APlanet's class, whose runtime defaults a spawned planet does not copy.
	AStellarSystemActor* SpawnSystem(UStellarSystemDefinition* Definition)
	{
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
		System->Definition = Definition;
		System->FinishSpawning(FTransform::Identity);
		System->RebuildBodies();
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : System->GetPlanets())
		{
			PlanetVisual->ApplyTo(*Entry.Value);
			Entry.Value->ExecuteConstruction(Entry.Value->GetActorTransform(), nullptr, nullptr);
			TestTrue(*FString::Printf(TEXT("%s can capture"), *Entry.Key.ToString()), Entry.Value->CanCapture());
		}
		TestEqual(TEXT("planets built"), System->GetPlanets().Num(), Definition->Planets.Num());
		return System;
	}

	const TArray<TObjectPtr<UDeliveryOrder>>& Orders() const
	{
		return Round.Board->GetOrders();
	}

	void AddStrategy(UOrderStrategy* Strategy, float Weight) const
	{
		FWeightedOrderStrategy& Entry = Config->Strategies.AddDefaulted_GetRef();
		Entry.Strategy = Strategy;
		Entry.Weight = Weight;
	}

	URandomPlanetPairStrategy* MakePairStrategy(UCargoTypeDefinition* Cargo) const
	{
		URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		Strategy->CargoType = Cargo;
		return Strategy;
	}

	UGateShotStrategy* MakeGateStrategy(UStellarSystemDefinition* PickupSystem) const
	{
		UGateShotStrategy* Strategy = NewObject<UGateShotStrategy>(GetTransientPackage());
		Strategy->CargoType = CargoType;
		Strategy->PickupSystem = PickupSystem;
		return Strategy;
	}

	/** Serves and completes the board's only order, so the director offers the next one. */
	void CompleteOnlyOrder()
	{
		if (!TestEqual(TEXT("one order to complete"), Orders().Num(), 1))
		{
			return;
		}
		const UDeliveryOrder* Order = Orders()[0];
		const FOrderId Id = Order->GetId();
		const FDeliveryDestination Destination = Order->GetDestinations()[0];
		Round.Board->TryPickup(Id, nullptr);
		if (Destination.Kind == EDestinationKind::GateShot)
		{
			Round.Router->ReportCargoImpact(nullptr, Id, Destination.Place, FVector::ZeroVector);
		}
		else
		{
			Round.Router->ReportShipArrival(nullptr, Id, Destination.Place);
		}
		TestEqual(TEXT("order completed"), Orders().Num(), 0);
	}

	EDestinationKind OfferedKind() const
	{
		return Orders().Num() > 0 ? Orders()[0]->GetDestinations()[0].Kind : EDestinationKind::ShipArrival;
	}

	void RegisterGate() const
	{
		Round.Router->RegisterShootingGate(World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity));
	}

END_DEFINE_SPEC(FOrderDirectorSpec)

void FOrderDirectorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		Round = DeliveryTest::SpawnRound(World);
		if (TestNotNull(TEXT("board"), Round.Board))
		{
			Director = DeliveryTest::AddComponent<UOrderDirectorComponent>(*Round.Board->GetOwner());
		}
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Config = NewObject<UOrderDirectorConfig>(GetTransientPackage());
		AddStrategy(MakePairStrategy(CargoType), 1.f);
		if (Director)
		{
			Director->SetConfig(Config);
		}
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Round = {};
		Director = nullptr;
		Config = nullptr;
		CargoType = nullptr;
		PlanetVisual.Reset();
	});

	It("adds one order of the strategy's cargo type to an empty board", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };

		TestTrue(TEXT("offered"), Director->TryOfferOrder());
		if (TestEqual(TEXT("orders"), Orders().Num(), 1))
		{
			const UDeliveryOrder* Order = Orders()[0];
			TestTrue(TEXT("cargo type"), Order->GetCargoType() == CargoType);
			TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, Home->GetFName());
			TestTrue(TEXT("distinct places"), Order->GetPickupPlace() != Order->GetDestinations()[0].Place);
		}
	});

	It("adds no order while the board has one", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		Round.Board->Add(nullptr, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));

		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 1);
	});

	It("never chooses a planet of a system outside AllowedSystems", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(2);
		UStellarSystemDefinition* Other = MakeDefinition(3);
		SpawnSystem(Home);
		SpawnSystem(Other);
		Config->AllowedSystems = { Home };

		const FOrderCandidates Candidates = Director->CollectCandidates();
		TestEqual(TEXT("allowed candidates"), Candidates.Allowed.Num(), 2);
		for (const FDeliveryPlaceRef& Place : Candidates.Allowed)
		{
			TestEqual(TEXT("candidate system"), Place.SystemId, Home->GetFName());
		}
		TestEqual(TEXT("every capturable planet"), Candidates.All.Num(), 5);
		TestFalse(TEXT("no shooting gate"), Candidates.bHasShootingGate);
		if (TestTrue(TEXT("offered"), Director->TryOfferOrder()))
		{
			const UDeliveryOrder* Order = Orders()[0];
			TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, Home->GetFName());
			TestEqual(TEXT("destination system"), Order->GetDestinations()[0].Place.SystemId, Home->GetFName());
		}
	});

	It("adds no order when AllowedSystems is empty", [this]()
	{
		SpawnSystem(MakeDefinition(3));
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order without a strategy", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		Config->Strategies.Reset();
		TestFalse(TEXT("no entry"), Director->TryOfferOrder());
		AddStrategy(nullptr, 1.f);
		TestFalse(TEXT("an entry without a strategy"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order while the round opening plays, and adds one once it ends", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		RoundClock->BeginRoundForTest(true, 5.f);

		TestFalse(TEXT("offered during the opening"), Director->TryOfferOrder());
		TestEqual(TEXT("orders during the opening"), Orders().Num(), 0);
		RoundClock->AdvanceForTest(5.f);
		TestTrue(TEXT("offered after the opening"), Director->TryOfferOrder());
	});

	It("adds no order after the round ends", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		RoundClock->BeginRoundForTest(true, 0.f);
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());

		TestFalse(TEXT("offered after the end"), Director->TryOfferOrder());
		TestEqual(TEXT("orders after the end"), Orders().Num(), 0);
	});

	It("adds no order without a config", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Director->SetConfig(nullptr);
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order when fewer than two planets can be chosen", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(1);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	Describe("with several strategies", [this]()
	{
		BeforeEach([this]()
		{
			HomeSystem = MakeDefinition(2);
			UStellarSystemDefinition* Other = MakeDefinition(2);
			SpawnSystem(HomeSystem);
			SpawnSystem(Other);
			Config->AllowedSystems = { HomeSystem };
			Config->Strategies.Reset();
		});

		AfterEach([this]()
		{
			HomeSystem = nullptr;
		});

		It("never picks an entry of weight 0 by chance", [this]()
		{
			UCargoTypeDefinition* NeverCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			AddStrategy(MakePairStrategy(NeverCargo), 0.f);
			AddStrategy(MakePairStrategy(CargoType), 1.f);
			for (int32 Trial = 0; Trial < 10; ++Trial)
			{
				if (!TestTrue(TEXT("offered"), Director->TryOfferOrder()))
				{
					return;
				}
				TestTrue(TEXT("weighted entry's cargo"), Orders()[0]->GetCargoType() == CargoType);
				CompleteOnlyOrder();
			}
		});

		It("picks every entry of positive weight over many orders", [this]()
		{
			UCargoTypeDefinition* OtherCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			AddStrategy(MakePairStrategy(OtherCargo), 1.f);
			AddStrategy(MakePairStrategy(CargoType), 1.f);
			int32 OtherCount = 0;
			for (int32 Trial = 0; Trial < 40; ++Trial)
			{
				if (!TestTrue(TEXT("offered"), Director->TryOfferOrder()))
				{
					return;
				}
				OtherCount += Orders()[0]->GetCargoType() == OtherCargo ? 1 : 0;
				CompleteOnlyOrder();
			}
			TestTrue(TEXT("both entries picked"), OtherCount > 0 && OtherCount < 40);
		});

		It("offers no GateShot order while the world has no shooting gate", [this]()
		{
			AddStrategy(MakeGateStrategy(HomeSystem), 1.f);
			TestFalse(TEXT("offered"), Director->TryOfferOrder());
			TestEqual(TEXT("orders"), Orders().Num(), 0);
		});

		It("falls back to another entry when the picked one makes no order", [this]()
		{
			AddStrategy(MakeGateStrategy(HomeSystem), 1000.f);
			AddStrategy(MakePairStrategy(CargoType), 1.f);
			for (int32 Trial = 0; Trial < 5; ++Trial)
			{
				if (!TestTrue(TEXT("offered"), Director->TryOfferOrder()))
				{
					return;
				}
				TestEqual(TEXT("fallback kind"), static_cast<int32>(OfferedKind()), static_cast<int32>(EDestinationKind::ShipArrival));
				CompleteOnlyOrder();
			}
		});

		It("offers a GateShot order to another system once a shooting gate is registered", [this]()
		{
			AddStrategy(MakeGateStrategy(HomeSystem), 1.f);
			RegisterGate();
			TestTrue(TEXT("gate known"), Director->CollectCandidates().bHasShootingGate);
			if (TestTrue(TEXT("offered"), Director->TryOfferOrder()))
			{
				const UDeliveryOrder* Order = Orders()[0];
				TestEqual(TEXT("kind"), static_cast<int32>(OfferedKind()), static_cast<int32>(EDestinationKind::GateShot));
				TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, HomeSystem->GetFName());
				TestTrue(TEXT("target in another system"), Order->GetDestinations()[0].Place.SystemId != HomeSystem->GetFName());
			}
		});

		It("takes the first order from FirstOrderStrategyIndex whatever its weight, then picks by weight", [this]()
		{
			AddStrategy(MakePairStrategy(CargoType), 1.f);
			AddStrategy(MakeGateStrategy(HomeSystem), 0.f);
			Config->FirstOrderStrategyIndex = 1;
			RegisterGate();
			if (!TestTrue(TEXT("first offered"), Director->TryOfferOrder()))
			{
				return;
			}
			TestEqual(TEXT("first kind"), static_cast<int32>(OfferedKind()), static_cast<int32>(EDestinationKind::GateShot));
			CompleteOnlyOrder();
			for (int32 Trial = 0; Trial < 5; ++Trial)
			{
				if (!TestTrue(TEXT("offered"), Director->TryOfferOrder()))
				{
					return;
				}
				TestEqual(TEXT("later kind"), static_cast<int32>(OfferedKind()), static_cast<int32>(EDestinationKind::ShipArrival));
				CompleteOnlyOrder();
			}
		});

		It("ignores a FirstOrderStrategyIndex outside Strategies", [this]()
		{
			AddStrategy(MakePairStrategy(CargoType), 1.f);
			Config->FirstOrderStrategyIndex = 5;
			TestTrue(TEXT("offered"), Director->TryOfferOrder());
		});
	});
}

#endif
