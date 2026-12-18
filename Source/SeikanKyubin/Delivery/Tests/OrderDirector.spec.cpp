#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "Progression/SKKBProgressionComponent.h"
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
	UCargoTypeDefinition* LockedCargo = nullptr;
	USKKBProgressionComponent* Progression = nullptr;
	UStellarSystemDefinition* HomeSystem = nullptr;
	UStellarSystemDefinition* OtherSystem = nullptr;
	/** HomeSystem's index in Config->Systems, for the specs with several strategies. */
	int32 Home = INDEX_NONE;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
	TArray<FDeliveryFact> Offers;

	void RecordOffers()
	{
		Offers.Reset();
		Round.Events->OnFact.AddLambda([this](const FDeliveryFact& Fact)
		{
			if (Fact.Type == DeliveryTags::OrderOffered) Offers.Add(Fact);
		});
	}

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
	UStellarSystemDefinition* SpawnSystem(int32 PlanetCount)
	{
		UStellarSystemDefinition* Definition = MakeDefinition(PlanetCount);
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
		TestEqual(TEXT("planets built"), System->GetPlanets().Num(), PlanetCount);
		return Definition;
	}

	const TArray<TObjectPtr<UDeliveryOrder>>& Orders() const
	{
		return Round.Board->GetOrders();
	}

	int32 CountPickupsIn(const UStellarSystemDefinition* System) const
	{
		return Algo::CountIf(Orders(), [System](const UDeliveryOrder* Order)
		{
			return Order->GetPickupPlace().SystemId == System->GetFName();
		});
	}

	int32 AddSystem(UStellarSystemDefinition* System, int32 MinOfferedOrders) const
	{
		FSystemOrderSettings& Settings = Config->Systems.AddDefaulted_GetRef();
		Settings.System = System;
		Settings.MinOfferedOrders = MinOfferedOrders;
		return Config->Systems.Num() - 1;
	}

	void AddStrategy(int32 SystemIndex, UOrderStrategy* Strategy, float Weight) const
	{
		FWeightedOrderStrategy& Entry = Config->Systems[SystemIndex].Strategies.AddDefaulted_GetRef();
		Entry.Strategy = Strategy;
		Entry.Weight = Weight;
	}

	URandomPlanetPairStrategy* MakePairStrategy(UCargoTypeDefinition* Cargo, EPlanetPairScope Scope = EPlanetPairScope::SameSystem) const
	{
		URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		Strategy->CargoType = Cargo;
		Strategy->Scope = Scope;
		return Strategy;
	}

	void PickUp(UDeliveryOrder& Order)
	{
		TestTrue(TEXT("picked up"), Round.Board->TryPickup(Order.GetId(), nullptr));
	}

	void Deliver(UDeliveryOrder& Order)
	{
		const FOrderId Id = Order.GetId();
		TestTrue(TEXT("destination served"), Order.TryMarkDestinationServed(EDestinationKind::ShipArrival, Order.GetDestinations()[0].Place));
		TestTrue(TEXT("order completed by the board"), Round.Board->Complete(Id));
	}

	/** Picks up and delivers the board's only order, so the director offers the next one. */
	void CompleteOnlyOrder()
	{
		if (!TestEqual(TEXT("one order to complete"), Orders().Num(), 1))
		{
			return;
		}
		UDeliveryOrder* Order = Orders()[0];
		PickUp(*Order);
		Deliver(*Order);
		TestEqual(TEXT("order completed"), Orders().Num(), 0);
	}

	EDestinationKind OfferedKind() const
	{
		return Orders().Num() > 0 ? Orders()[0]->GetDestinations()[0].Kind : EDestinationKind::ShipArrival;
	}

	EOrderObjective OfferedObjective() const
	{
		return Orders().Num() > 0 ? Orders()[0]->GetObjective() : EOrderObjective::None;
	}

	/** 40 orders in a row that only the ship can deliver. */
	void ExpectOnlyShipOrders()
	{
		for (int32 Trial = 0; Trial < 40; ++Trial)
		{
			if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
			{
				return;
			}
			TestNotEqual(TEXT("objective"), OfferedObjective(), EOrderObjective::ShootingGate);
			TestEqual(TEXT("kind"), OfferedKind(), EDestinationKind::ShipArrival);
			CompleteOnlyOrder();
		}
	}

	/** The owner gets a progression component: CargoType is unlocked at start, LockedCargo is not. */
	void AddProgression()
	{
		Progression = DeliveryTest::AddComponent<USKKBProgressionComponent>(*Round.Board->GetOwner());
		CargoType->bUnlockedAtStart = true;
		LockedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
	}

	/** One home system that offers MinOfferedOrders orders of CargoType or LockedCargo with the same chance. */
	void SpawnHomeWithBothCargos(int32 PlanetCount, int32 MinOfferedOrders)
	{
		AddProgression();
		HomeSystem = SpawnSystem(PlanetCount);
		Home = AddSystem(HomeSystem, MinOfferedOrders);
		AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
		AddStrategy(Home, MakePairStrategy(LockedCargo), 1.f);
	}

	FVector PickupLocation(const UDeliveryOrder& Order) const
	{
		const FDeliveryPlaceRef& Pickup = Order.GetPickupPlace();
		return AStellarSystemActor::FindPlanetInWorld(World, Pickup.SystemId, Pickup.PlanetId)->GetActorLocation();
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
		LockedCargo = nullptr;
		Progression = nullptr;
		HomeSystem = nullptr;
		OtherSystem = nullptr;
		Home = INDEX_NONE;
		PlanetVisual.Reset();
	});

	It("marks every initial offer across systems once per round and preserves refill events", [this]()
	{
		RecordOffers();
		AddStrategy(AddSystem(SpawnSystem(3), 1), MakePairStrategy(CargoType), 1.f);
		AddStrategy(AddSystem(SpawnSystem(4), 2), MakePairStrategy(CargoType), 1.f);
		UGameRoundClockComponent* Clock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		for (int32 RoundIndex = 0; RoundIndex < 2; ++RoundIndex)
		{
			Director->BeginRound();
			Clock->BeginRoundForTest(true, 5.f);
			TestEqual(TEXT("intro"), Director->TryOfferOrders(), 0);
			Clock->AdvanceForTest(5.f);
			Offers.Reset();
			if (!TestEqual(TEXT("initial orders"), Director->TryOfferOrders(), 3)) return;
			if (!TestEqual(TEXT("all events published"), Offers.Num(), 3)) return;
			for (int32 Index = 0; Index < Offers.Num(); ++Index)
			{
				TestTrue(TEXT("initial offer"), Offers[Index].bInitialRoundOffer);
				TestEqual(TEXT("order preserved"), Offers[Index].OrderId.Value, Orders()[Index]->GetId().Value);
			}
			Round.Board->WithdrawAll();
			Offers.Reset();
			TestEqual(TEXT("refill"), Director->TryOfferOrders(), 3);
			TestEqual(TEXT("refill events"), Offers.Num(), 3);
			for (const FDeliveryFact& Offer : Offers) TestFalse(TEXT("ordinary refill"), Offer.bInitialRoundOffer);
			Round.Board->WithdrawAll();
		}
	});

	It("retries an empty initial fill but treats a later partial top up as gameplay", [this]()
	{
		RecordOffers();
		Director->BeginRound();
		const int32 First = AddSystem(SpawnSystem(3), 1);
		const int32 Second = AddSystem(SpawnSystem(3), 1);
		TestEqual(TEXT("no strategy yet"), Director->TryOfferOrders(), 0);
		AddStrategy(First, MakePairStrategy(CargoType), 1.f);
		TestEqual(TEXT("partial"), Director->TryOfferOrders(), 1);
		AddStrategy(Second, MakePairStrategy(CargoType), 1.f);
		TestEqual(TEXT("top up"), Director->TryOfferOrders(), 1);
		if (!TestEqual(TEXT("two events"), Offers.Num(), 2)) return;
		TestTrue(TEXT("first success"), Offers[0].bInitialRoundOffer);
		TestFalse(TEXT("next fill"), Offers[1].bInitialRoundOffer);
	});

	It("keeps explicit orders, prefilled boards and unlock replacements audible", [this]()
	{
		RecordOffers();
		SpawnHomeWithBothCargos(6, 2);
		Director->BeginRound();
		FOrderId Id;
		TestTrue(TEXT("explicit order"), Director->AddOrderOfCargo(*CargoType, Id));
		TestEqual(TEXT("prefilled board"), Director->TryOfferOrders(), 1);
		Progression->Unlock(*LockedCargo);
		TestTrue(TEXT("replacement"), Director->ReplaceNearestOffer(*LockedCargo, FVector::ZeroVector));
		TestEqual(TEXT("three offers"), Offers.Num(), 3);
		for (const FDeliveryFact& Offer : Offers) TestFalse(TEXT("ordinary offer"), Offer.bInitialRoundOffer);
	});

	It("tops every system up to its MinOfferedOrders with pickups in that system", [this]()
	{
		HomeSystem = SpawnSystem(3);
		OtherSystem = SpawnSystem(4);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		AddStrategy(AddSystem(OtherSystem, 2), MakePairStrategy(CargoType), 1.f);

		TestEqual(TEXT("added"), Director->TryOfferOrders(), 3);
		TestEqual(TEXT("home pickups"), CountPickupsIn(HomeSystem), 1);
		TestEqual(TEXT("other pickups"), CountPickupsIn(OtherSystem), 2);
		TSet<FName> PickupPlanets;
		for (const UDeliveryOrder* Order : Orders())
		{
			TestTrue(TEXT("cargo type"), Order->GetCargoType() == CargoType);
			TestEqual(TEXT("offered"), Order->GetState(), EOrderState::Offered);
			PickupPlanets.Add(FName(Order->GetPickupPlace().SystemId.ToString() + Order->GetPickupPlace().PlanetId.ToString()));
		}
		TestEqual(TEXT("distinct pickups"), PickupPlanets.Num(), 3);
		TestEqual(TEXT("nothing more while every system is full"), Director->TryOfferOrders(), 0);
	});

	It("adds no order while one is carried, then keeps the offered ones and tops up after the delivery", [this]()
	{
		HomeSystem = SpawnSystem(4);
		AddStrategy(AddSystem(HomeSystem, 2), MakePairStrategy(CargoType), 1.f);
		if (!TestEqual(TEXT("first fill"), Director->TryOfferOrders(), 2))
		{
			return;
		}
		UDeliveryOrder* Carried = Orders()[0];
		const FOrderId WaitingId = Orders()[1]->GetId();

		PickUp(*Carried);
		TestEqual(TEXT("added while carrying"), Director->TryOfferOrders(), 0);
		Deliver(*Carried);
		TestEqual(TEXT("added after the delivery"), Director->TryOfferOrders(), 1);
		TestEqual(TEXT("orders"), Orders().Num(), 2);
		TestNotNull(TEXT("waiting order kept"), Round.Board->FindOrder(WaitingId));
	});

	It("offers pickups only in the systems of Config, and never at a pickup already offered", [this]()
	{
		HomeSystem = SpawnSystem(2);
		OtherSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);

		FOrderCandidates Candidates = Director->CollectCandidates(*Round.Board, *HomeSystem);
		TestEqual(TEXT("pickup system"), Candidates.PickupSystemId, HomeSystem->GetFName());
		TestEqual(TEXT("free pickups"), Candidates.Pickups.Num(), 2);
		TestEqual(TEXT("every capturable planet"), Candidates.All.Num(), 5);
		TestFalse(TEXT("no shooting gate"), Candidates.bHasShootingGate);

		if (TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
		{
			TestEqual(TEXT("pickup system"), Orders()[0]->GetPickupPlace().SystemId, HomeSystem->GetFName());
			Candidates = Director->CollectCandidates(*Round.Board, *HomeSystem);
			TestEqual(TEXT("free pickups after the offer"), Candidates.Pickups.Num(), 1);
			TestFalse(TEXT("offered pickup taken"), Candidates.Pickups.Contains(Orders()[0]->GetPickupPlace()));
		}
	});

	It("never offers the next pickup at the planet of the last delivery", [this]()
	{
		HomeSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		for (int32 Trial = 0; Trial < 30; ++Trial)
		{
			Director->TryOfferOrders();
			if (!TestEqual(TEXT("one order"), Orders().Num(), 1)) return;
			const FDeliveryPlaceRef Delivered = Orders()[0]->GetDestinations()[0].Place;
			CompleteOnlyOrder();
			Director->TryOfferOrders();
			if (!TestEqual(TEXT("the next order"), Orders().Num(), 1)) return;
			TestFalse(TEXT("picked up where the last cargo arrived"), Orders()[0]->GetPickupPlace() == Delivered);
		}
	});

	It("never lets an order wait at the destination of another order", [this]()
	{
		HomeSystem = SpawnSystem(6);
		AddStrategy(AddSystem(HomeSystem, 3), MakePairStrategy(CargoType), 1.f);
		for (int32 Trial = 0; Trial < 30; ++Trial)
		{
			Director->TryOfferOrders();
			if (!TestEqual(TEXT("three orders"), Orders().Num(), 3)) return;
			for (const UDeliveryOrder* Delivering : Orders())
			{
				TestFalse(TEXT("an order waits at a destination"), Orders().ContainsByPredicate([Delivering](const UDeliveryOrder* Waiting)
				{
					return Waiting->GetPickupPlace() == Delivering->GetDestinations()[0].Place;
				}));
			}
			UDeliveryOrder* Order = Orders()[0];
			PickUp(*Order);
			Deliver(*Order);
		}
	});

	It("keeps an order of AddOrderOfCargo away from the planets of the waiting orders", [this]()
	{
		HomeSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		for (int32 Trial = 0; Trial < 20; ++Trial)
		{
			Director->TryOfferOrders();
			FOrderId Id;
			TestTrue(TEXT("added"), Director->AddOrderOfCargo(*CargoType, Id));
			if (!TestEqual(TEXT("two orders"), Orders().Num(), 2)) return;
			const UDeliveryOrder* Waiting = Orders()[0];
			const UDeliveryOrder* Added = Orders()[1];
			TestFalse(TEXT("delivers where an order waits"), Added->GetDestinations()[0].Place == Waiting->GetPickupPlace());
			TestFalse(TEXT("waits at a destination"), Added->GetPickupPlace() == Waiting->GetDestinations()[0].Place);
			Round.Board->WithdrawAll();
		}
	});

	It("still fills a system whose planets are all taken by other orders", [this]()
	{
		HomeSystem = SpawnSystem(2);
		AddStrategy(AddSystem(HomeSystem, 2), MakePairStrategy(CargoType), 1.f);
		TestEqual(TEXT("added"), Director->TryOfferOrders(), 2);
	});

	It("forgets the last delivery when the round's orders are withdrawn", [this]()
	{
		HomeSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		bool bOfferedAtDelivery = false;
		for (int32 Trial = 0; Trial < 40 && !bOfferedAtDelivery; ++Trial)
		{
			Director->TryOfferOrders();
			if (!TestEqual(TEXT("one order"), Orders().Num(), 1)) return;
			const FDeliveryPlaceRef Delivered = Orders()[0]->GetDestinations()[0].Place;
			CompleteOnlyOrder();
			Round.Board->WithdrawAll();
			Director->TryOfferOrders();
			if (!TestEqual(TEXT("the new round's order"), Orders().Num(), 1)) return;
			bOfferedAtDelivery = Orders()[0]->GetPickupPlace() == Delivered;
			Round.Board->WithdrawAll();
		}
		TestTrue(TEXT("the planet is offered again"), bOfferedAtDelivery);
	});

	Describe("with a progression component on its owner", [this]()
	{
		It("never offers a locked cargo, and offers it once it is unlocked", [this]()
		{
			SpawnHomeWithBothCargos(3, 1);
			for (int32 Draw = 0; Draw < 20; ++Draw)
			{
				Director->TryOfferOrders();
				if (!TestEqual(TEXT("one order"), Orders().Num(), 1)) return;
				TestTrue(TEXT("the unlocked cargo"), Orders()[0]->GetCargoType() == CargoType);
				CompleteOnlyOrder();
			}

			Progression->Unlock(*LockedCargo);
			bool bOfferedUnlocked = false;
			for (int32 Draw = 0; Draw < 40 && !bOfferedUnlocked; ++Draw)
			{
				Director->TryOfferOrders();
				bOfferedUnlocked = Orders()[0]->GetCargoType() == LockedCargo;
				CompleteOnlyOrder();
			}
			TestTrue(TEXT("offered after the unlock"), bOfferedUnlocked);
		});

		It("replaces the offered order nearest to the ship with an order of the unlocked cargo", [this]()
		{
			SpawnHomeWithBothCargos(4, 2);
			if (!TestEqual(TEXT("first fill"), Director->TryOfferOrders(), 2)) return;
			const FOrderId KeptId = Orders()[0]->GetId();
			const FOrderId NearId = Orders()[1]->GetId();
			const FVector ShipLocation = PickupLocation(*Orders()[1]);

			Progression->Unlock(*LockedCargo);
			TestTrue(TEXT("replaced"), Director->ReplaceNearestOffer(*LockedCargo, ShipLocation));
			TestEqual(TEXT("orders"), Orders().Num(), 2);
			TestNotNull(TEXT("the far order stays"), Round.Board->FindOrder(KeptId));
			TestNull(TEXT("the near order is withdrawn"), Round.Board->FindOrder(NearId));
			for (const UDeliveryOrder* Order : Orders())
			{
				if (Order->GetId() != KeptId)
				{
					TestTrue(TEXT("the new order carries the unlocked cargo"), Order->GetCargoType() == LockedCargo);
				}
			}
		});

		It("replaces an offered order while another order is carried", [this]()
		{
			SpawnHomeWithBothCargos(4, 2);
			if (!TestEqual(TEXT("first fill"), Director->TryOfferOrders(), 2)) return;
			UDeliveryOrder* Carried = Orders()[0];
			PickUp(*Carried);

			Progression->Unlock(*LockedCargo);
			TestTrue(TEXT("replaced"), Director->ReplaceNearestOffer(*LockedCargo, FVector::ZeroVector));
			TestEqual(TEXT("orders"), Orders().Num(), 2);
			TestEqual(TEXT("the carried order stays carried"), Carried->GetState(), EOrderState::Carrying);
			TestTrue(TEXT("the new order carries the unlocked cargo"), Orders()[1]->GetCargoType() == LockedCargo);
		});

		It("makes the next order of the unlocked cargo when no offered order can be replaced", [this]()
		{
			SpawnHomeWithBothCargos(3, 1);
			Progression->Unlock(*LockedCargo);
			for (int32 Round = 0; Round < 10; ++Round)
			{
				TestFalse(TEXT("nothing to replace"), Director->ReplaceNearestOffer(*LockedCargo, FVector::ZeroVector));
				Director->TryOfferOrders();
				if (!TestEqual(TEXT("one order"), Orders().Num(), 1)) return;
				TestTrue(TEXT("the unlocked cargo comes first"), Orders()[0]->GetCargoType() == LockedCargo);
				CompleteOnlyOrder();
			}
		});

		It("binds to the progression at BeginPlay, so an unlock replaces an offer by itself", [this]()
		{
			SpawnHomeWithBothCargos(4, 2);
			Round.Board->GetOwner()->DispatchBeginPlay();
			if (!TestEqual(TEXT("first fill"), Director->TryOfferOrders(), 2)) return;

			Progression->Unlock(*LockedCargo);
			TestTrue(TEXT("an offer carries the unlocked cargo"), Orders().ContainsByPredicate(
				[this](const UDeliveryOrder* Order) { return Order->GetCargoType() == LockedCargo; }));
		});

		It("adds a locked cargo from AddOrderOfCargo", [this]()
		{
			SpawnHomeWithBothCargos(3, 1);
			FOrderId Id;
			TestTrue(TEXT("added"), Director->AddOrderOfCargo(*LockedCargo, Id));
			TestEqual(TEXT("one order"), Orders().Num(), 1);
			TestTrue(TEXT("the locked cargo"), Orders()[0]->GetCargoType() == LockedCargo);
		});
	});

	It("adds one order of the requested cargo from AddOrderOfCargo", [this]()
	{
		HomeSystem = SpawnSystem(2);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		FOrderId Id;
		TestTrue(TEXT("added"), Director->AddOrderOfCargo(*CargoType, Id));
		if (TestEqual(TEXT("one order"), Orders().Num(), 1))
		{
			const UDeliveryOrder* Order = Orders()[0];
			TestEqual(TEXT("the id"), Order->GetId().Value, Id.Value);
			TestTrue(TEXT("the cargo"), Order->GetCargoType() == CargoType);
			TestEqual(TEXT("no objective"), Order->GetObjective(), EOrderObjective::None);
			TestEqual(TEXT("no target speed"), Order->GetTargetSpeedMs(), 0.f);
			TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, HomeSystem->GetFName());
		}
	});

	It("adds no order from AddOrderOfCargo while the round is not in play", [this]()
	{
		HomeSystem = SpawnSystem(2);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		RoundClock->BeginRoundForTest(true, 5.f);
		FOrderId Id;
		TestFalse(TEXT("refused"), Director->AddOrderOfCargo(*CargoType, Id));
		TestEqual(TEXT("no order"), Orders().Num(), 0);
	});

	It("makes no order from AddOrderOfCargo for a cargo with no matching strategy entry", [this]()
	{
		HomeSystem = SpawnSystem(2);
		Home = AddSystem(HomeSystem, 1);
		AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
		UCargoTypeDefinition* OtherCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		AddStrategy(Home, MakePairStrategy(OtherCargo), 0.f);
		UCargoTypeDefinition* UnknownCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		FOrderId Id;
		TestFalse(TEXT("no entry of positive weight"), Director->AddOrderOfCargo(*OtherCargo, Id));
		TestFalse(TEXT("a cargo the config never mentions"), Director->AddOrderOfCargo(*UnknownCargo, Id));
		TestEqual(TEXT("no order"), Orders().Num(), 0);
	});

	It("adds an order from skkb.Delivery.AddOrder and lists the cargos for an unknown name", [this]()
	{
		HomeSystem = SpawnSystem(2);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		AGameStateBase* GameState = World->SpawnActor<AGameStateBase>();
		World->SetGameState(GameState);
		UOrderBoardComponent* StateBoard = DeliveryTest::AddComponent<UOrderBoardComponent>(*GameState);
		DeliveryTest::AddComponent<UOrderDirectorComponent>(*GameState)->SetConfig(Config);

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			*FString::Printf(TEXT("skkb.Delivery.AddOrder %s"), *CargoType->GetName()), Output, World));
		TestTrue(*FString::Printf(TEXT("prints the cargo: %s"), *Output), Output.Contains(ProgressionDebug::CargoName(*CargoType)));
		if (TestEqual(TEXT("one order"), StateBoard->GetOrders().Num(), 1))
		{
			TestTrue(TEXT("the cargo"), StateBoard->GetOrders()[0]->GetCargoType() == CargoType);
		}

		FStringOutputDevice UnknownOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Delivery.AddOrder Nope"), UnknownOutput, World);
		TestTrue(*FString::Printf(TEXT("lists the cargos: %s"), *UnknownOutput),
			UnknownOutput.Contains(TEXT("no cargo named Nope; cargos: ")));
		TestEqual(TEXT("still one order"), StateBoard->GetOrders().Num(), 1);

		FStringOutputDevice UsageOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Delivery.AddOrder"), UsageOutput, World);
		TestTrue(TEXT("names the usage"), UsageOutput.Contains(TEXT("Usage: skkb.Delivery.AddOrder <CargoType>")));

		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		FStringOutputDevice EditorOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Delivery.AddOrder Special"), EditorOutput, EditorWorld);
		TestTrue(TEXT("refuses outside a game world"), EditorOutput.Contains(TEXT("PIE or a game world only")));
		EditorWorld->DestroyWorld(false);
	});

	It("adds no order without a config, a system or a strategy", [this]()
	{
		HomeSystem = SpawnSystem(3);
		TestEqual(TEXT("no system"), Director->TryOfferOrders(), 0);
		Home = AddSystem(HomeSystem, 1);
		TestEqual(TEXT("no strategy"), Director->TryOfferOrders(), 0);
		AddStrategy(Home, nullptr, 1.f);
		TestEqual(TEXT("an entry without a strategy"), Director->TryOfferOrders(), 0);
		AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
		Director->SetConfig(nullptr);
		TestEqual(TEXT("no config"), Director->TryOfferOrders(), 0);
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order while the round opening plays, and adds one once it ends", [this]()
	{
		HomeSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		RoundClock->BeginRoundForTest(true, 5.f);

		TestEqual(TEXT("added during the opening"), Director->TryOfferOrders(), 0);
		RoundClock->AdvanceForTest(5.f);
		TestEqual(TEXT("added after the opening"), Director->TryOfferOrders(), 1);
	});

	It("adds no order after the round ends", [this]()
	{
		HomeSystem = SpawnSystem(3);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
		RoundClock->BeginRoundForTest(true, 0.f);
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());

		TestEqual(TEXT("added after the end"), Director->TryOfferOrders(), 0);
	});

	It("adds no same-system order when the system has fewer than two planets", [this]()
	{
		HomeSystem = SpawnSystem(1);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType), 1.f);
		TestEqual(TEXT("added"), Director->TryOfferOrders(), 0);
	});

	It("delivers to another system when the strategy's Scope is OtherSystem", [this]()
	{
		HomeSystem = SpawnSystem(2);
		OtherSystem = SpawnSystem(2);
		AddStrategy(AddSystem(HomeSystem, 1), MakePairStrategy(CargoType, EPlanetPairScope::OtherSystem), 1.f);
		if (TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
		{
			TestEqual(TEXT("destination system"), Orders()[0]->GetDestinations()[0].Place.SystemId, OtherSystem->GetFName());
		}
	});

	Describe("with several strategies", [this]()
	{
		BeforeEach([this]()
		{
			HomeSystem = SpawnSystem(2);
			OtherSystem = SpawnSystem(2);
			Home = AddSystem(HomeSystem, 1);
		});

		It("never picks an entry of weight 0 by chance", [this]()
		{
			UCargoTypeDefinition* NeverCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			AddStrategy(Home, MakePairStrategy(NeverCargo), 0.f);
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			for (int32 Trial = 0; Trial < 10; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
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
			AddStrategy(Home, MakePairStrategy(OtherCargo), 1.f);
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			int32 OtherCount = 0;
			for (int32 Trial = 0; Trial < 40; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				OtherCount += Orders()[0]->GetCargoType() == OtherCargo ? 1 : 0;
				CompleteOnlyOrder();
			}
			TestTrue(TEXT("both entries picked"), OtherCount > 0 && OtherCount < 40);
		});

		It("gives each cargo the same chance however many entries it has", [this]()
		{
			UCargoTypeDefinition* FourEntryCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			for (int32 Entry = 0; Entry < 4; ++Entry)
			{
				AddStrategy(Home, MakePairStrategy(FourEntryCargo), 1.f);
			}
			constexpr int32 Trials = 80;
			int32 SingleCount = 0;
			for (int32 Trial = 0; Trial < Trials; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				SingleCount += Orders()[0]->GetCargoType() == CargoType ? 1 : 0;
				CompleteOnlyOrder();
			}
			TestTrue(*FString::Printf(TEXT("the single-entry cargo takes about half: %d of %d"), SingleCount, Trials),
				SingleCount > Trials / 3 && SingleCount < Trials * 2 / 3);
		});

		It("draws the four objectives equally when the cargo can use all of them", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->Systems[Home].bOffersShootingGate = true;
			RegisterGate();
			constexpr int32 Trials = 160;
			int32 Counts[4] = {};
			for (int32 Trial = 0; Trial < Trials; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				switch (OfferedObjective())
				{
				case EOrderObjective::None: ++Counts[0]; break;
				case EOrderObjective::MaxSpeed: ++Counts[1]; break;
				case EOrderObjective::ShootingGate: ++Counts[2]; break;
				case EOrderObjective::AverageSpeed: ++Counts[3]; break;
				}
				CompleteOnlyOrder();
			}
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Counts); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("objective %d drawn %d of %d"), Index, Counts[Index], Trials),
					Counts[Index] > Trials / 8 && Counts[Index] < Trials * 3 / 8);
			}
		});

		It("never draws a shooting gate for a cargo that does not allow it", [this]()
		{
			CargoType->bAllowsShootingGate = false;
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->Systems[Home].bOffersShootingGate = true;
			RegisterGate();
			ExpectOnlyShipOrders();
		});

		It("never draws a shooting gate in a system that does not offer it", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			RegisterGate();
			ExpectOnlyShipOrders();
		});

		It("draws the three ship objectives equally when no gate is registered", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->Systems[Home].bOffersShootingGate = true;
			constexpr int32 Trials = 120;
			constexpr int32 MinDraws = 20;
			constexpr int32 MaxDraws = 60;
			int32 GateCount = 0;
			int32 NormalCount = 0;
			int32 MaxSpeedCount = 0;
			int32 AverageSpeedCount = 0;
			for (int32 Trial = 0; Trial < Trials; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				switch (OfferedObjective())
				{
				case EOrderObjective::None: ++NormalCount; break;
				case EOrderObjective::MaxSpeed: ++MaxSpeedCount; break;
				case EOrderObjective::ShootingGate: ++GateCount; break;
				case EOrderObjective::AverageSpeed: ++AverageSpeedCount; break;
				}
				TestEqual(TEXT("ship route"), OfferedKind(), EDestinationKind::ShipArrival);
				CompleteOnlyOrder();
			}
			TestEqual(TEXT("no gate objective without a gate"), GateCount, 0);
			TestTrue(*FString::Printf(TEXT("Normal drawn %d of %d"), NormalCount, Trials),
				FMath::IsWithinInclusive(NormalCount, MinDraws, MaxDraws));
			TestTrue(*FString::Printf(TEXT("Max Speed drawn %d of %d"), MaxSpeedCount, Trials),
				FMath::IsWithinInclusive(MaxSpeedCount, MinDraws, MaxDraws));
			TestTrue(*FString::Printf(TEXT("Average Speed drawn %d of %d"), AverageSpeedCount, Trials),
				FMath::IsWithinInclusive(AverageSpeedCount, MinDraws, MaxDraws));
		});

		It("gives a Max Speed order its target speed", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->NormalWeight = 0.f;
			Config->AverageSpeedWeight = 0.f;
			if (TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
			{
				TestEqual(TEXT("kind"), OfferedKind(), EDestinationKind::ShipArrival);
				TestEqual(TEXT("objective"), OfferedObjective(), EOrderObjective::MaxSpeed);
				TestEqual(TEXT("target"), Orders()[0]->GetTargetSpeedMs(), 115.f);
			}
		});

		It("offers Average Speed by ship to every cargo, whether it allows a shooting gate or not", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			UCargoTypeDefinition* ShipCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			ShipCargo->bAllowsShootingGate = false;
			AddStrategy(Home, MakePairStrategy(ShipCargo), 1.f);
			Config->NormalWeight = 0.f;
			Config->MaxSpeedWeight = 0.f;
			Config->ShootingGateWeight = 0.f;
			TSet<const UCargoTypeDefinition*> OfferedCargo;
			for (int32 Trial = 0; Trial < 30 && OfferedCargo.Num() < 2; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				const UDeliveryOrder* Order = Orders()[0];
				TestEqual(TEXT("average speed objective"), Order->GetObjective(), EOrderObjective::AverageSpeed);
				TestEqual(TEXT("ship arrival"), OfferedKind(), EDestinationKind::ShipArrival);
				TestEqual(TEXT("default target"), Order->GetTargetSpeedMs(), 60.f);
				OfferedCargo.Add(Order->GetCargoType());
				CompleteOnlyOrder();
			}
			TestTrue(TEXT("gate cargo offered"), OfferedCargo.Contains(CargoType));
			TestTrue(TEXT("ship cargo offered"), OfferedCargo.Contains(ShipCargo));
		});

		It("offers a gate order to another system once a shooting gate is registered", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->Systems[Home].bOffersShootingGate = true;
			Config->NormalWeight = 0.f;
			Config->MaxSpeedWeight = 0.f;
			Config->AverageSpeedWeight = 0.f;
			RegisterGate();
			TestTrue(TEXT("gate known"), Director->CollectCandidates(*Round.Board, *HomeSystem).bHasShootingGate);
			if (TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
			{
				const UDeliveryOrder* Order = Orders()[0];
				TestEqual(TEXT("kind"), OfferedKind(), EDestinationKind::ShipArrivalOrGateShot);
				TestEqual(TEXT("objective"), static_cast<int32>(OfferedObjective()),
					static_cast<int32>(EOrderObjective::ShootingGate));
				TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, HomeSystem->GetFName());
				TestEqual(TEXT("target system"), Order->GetDestinations()[0].Place.SystemId, OtherSystem->GetFName());
			}
		});

		It("takes FirstOrderSystem's first order from FirstOrderStrategyIndex whatever its weight, then draws", [this]()
		{
			UCargoTypeDefinition* FirstCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			AddStrategy(Home, MakePairStrategy(FirstCargo), 0.f);
			Config->FirstOrderSystem = HomeSystem;
			Config->FirstOrderStrategyIndex = 1;
			Config->MaxSpeedWeight = 0.f;
			Config->AverageSpeedWeight = 0.f;
			if (!TestEqual(TEXT("first added"), Director->TryOfferOrders(), 1))
			{
				return;
			}
			TestTrue(TEXT("first cargo"), Orders()[0]->GetCargoType() == FirstCargo);
			TestEqual(TEXT("first objective"), OfferedObjective(), EOrderObjective::None);
			CompleteOnlyOrder();
			for (int32 Trial = 0; Trial < 5; ++Trial)
			{
				if (!TestEqual(TEXT("added"), Director->TryOfferOrders(), 1))
				{
					return;
				}
				TestTrue(TEXT("later cargo"), Orders()[0]->GetCargoType() == CargoType);
				TestEqual(TEXT("later objective"), OfferedObjective(), EOrderObjective::None);
				CompleteOnlyOrder();
			}
		});

		It("ignores a FirstOrderStrategyIndex outside the system's Strategies", [this]()
		{
			AddStrategy(Home, MakePairStrategy(CargoType), 1.f);
			Config->FirstOrderSystem = HomeSystem;
			Config->FirstOrderStrategyIndex = 5;
			TestEqual(TEXT("added"), Director->TryOfferOrders(), 1);
		});
	});
}

#endif
