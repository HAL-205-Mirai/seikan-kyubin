#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/DeliverySite.h"
#include "EngineUtils.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoShotSpec, "SKKB.Delivery.CargoShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	APlanet* TargetPlanet = nullptr;
	UCargoTypeDefinition* GateCargo = nullptr;
	TArray<FDeliveryFact> Facts;

	const FName TestSystemId = DeliveryTest::MakePlace(NAME_None).SystemId;
	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef TargetPlace = DeliveryTest::MakePlace(TEXT("planet-0"));
	const FVector GateLocation = FVector(5000.0, 0.0, 0.0);
	const FVector LaunchDirection = FVector(0.0, 1.0, 0.0);
	static constexpr float ShotDurationS = 1.f;

	UCargoShotMotion* MakeShotMotion(float SpeedCmS, float MinDurationS, float MaxDurationS) const
	{
		UCargoShotMotion* Motion = NewObject<UCargoShotMotion>(GetTransientPackage());
		Motion->SpeedCmS = SpeedCmS;
		Motion->MinDurationS = MinDurationS;
		Motion->MaxDurationS = MaxDurationS;
		return Motion;
	}

	/** A system named like DeliveryTest::MakePlace's, whose planet-0 is the shots' target. */
	APlanet* SpawnTargetPlanet() const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, TestSystemId);
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
		const FTransform Where(FVector(0.0, 0.0, -5000.0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
		System->Definition = Definition;
		System->FinishSpawning(Where);
		return AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
	}

	UOrderBoardComponent* Board() const { return GameState->GetOrderBoard(); }
	UCargoShotComponent* Shots() const { return GameState->GetCargoShot(); }

	FOrderId AddCarryingGateOrder(const UCargoTypeDefinition* CargoType, EDestinationKind Kind = EDestinationKind::GateShot)
	{
		FDeliveryDestination Destination = DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId);
		Destination.Kind = Kind;
		const FOrderId Id = Board()->Add(CargoType, PickupPlace, Destination);
		Board()->TryPickup(Id, Ship);
		return Id;
	}

	int32 CountFacts(const FGameplayTag& Type) const
	{
		return Facts.FilterByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; }).Num();
	}

	void ExpectState(const TCHAR* What, FOrderId Id, EOrderState Expected)
	{
		const UDeliveryOrder* Order = Board()->FindOrder(Id);
		if (TestNotNull(What, Order))
		{
			TestEqual(What, static_cast<int32>(Order->GetState()), static_cast<int32>(Expected));
		}
	}

	int32 PendingScoreDeliveries() const
	{
		return Ship->GetScoreComponent()->GetPendingDeliveriesForTest().Num();
	}

END_DEFINE_SPEC(FCargoShotSpec)

void FCargoShotSpec::Define()
{
	BeforeEach([this]()
	{
		Facts.Reset();
		GateCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		GateCargo->SlotTag = DeliveryTags::CargoSlotSpecial;
		GateCargo->ShotMotion = MakeShotMotion(1000000.f, ShotDurationS, ShotDurationS);

		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("cargo shot"), GameState->GetCargoShot()))
		{
			return;
		}
		World->SetGameState(GameState);
		TargetPlanet = SpawnTargetPlanet();
		TestNotNull(TEXT("target planet"), TargetPlanet);
		// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (TestNotNull(TEXT("ship"), Ship) && TestNotNull(TEXT("hold"), Ship->GetCargoHold()))
		{
			Ship->DispatchBeginPlay();
		}
		GameState->GetDeliveryEvents()->OnFact.AddLambda([this](const FDeliveryFact& Fact) { Facts.Add(Fact); });
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		GameState = nullptr;
		Ship = nullptr;
		TargetPlanet = nullptr;
		GateCargo = nullptr;
		Facts.Reset();
	});

	It("publishes Offered, PickedUp, Launched, Delivered, Completed in order for a gate shot", [this]()
	{
		if (!Ship || !TargetPlanet)
		{
			return;
		}
		const FOrderId Id = AddCarryingGateOrder(GateCargo);
		TestTrue(TEXT("launched"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
		Shots()->Advance(ShotDurationS + 0.1f);

		const TArray<FGameplayTag> Expected = { DeliveryTags::OrderOffered, DeliveryTags::CargoPickedUp,
			DeliveryTags::CargoLaunched, DeliveryTags::CargoDelivered, DeliveryTags::OrderCompleted };
		if (!TestEqual(TEXT("facts"), Facts.Num(), Expected.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Expected.Num(); ++Index)
		{
			TestTrue(*FString::Printf(TEXT("fact %d is %s"), Index, *Expected[Index].ToString()), Facts[Index].Type == Expected[Index]);
			TestTrue(*FString::Printf(TEXT("fact %d order"), Index), Facts[Index].OrderId == Id);
		}
		TestTrue(TEXT("launched ship"), Facts[2].Ship.Get() == Ship);
		TestTrue(TEXT("launched place is the target"), Facts[2].Place == TargetPlace);
		TestEqual(TEXT("launched location is the gate"), Facts[2].Location, GateLocation);
		TestTrue(TEXT("delivered ship is the launcher"), Facts[3].Ship.Get() == Ship);
		TestTrue(TEXT("delivered place"), Facts[3].Place == TargetPlace);
		TestEqual(TEXT("delivered location is the planet"), Facts[3].Location, TargetPlanet->GetActorLocation());
		TestNull(TEXT("order removed"), Board()->FindOrder(Id));
	});

	It("delivers and scores only once the shot's duration has passed", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FOrderId Id = AddCarryingGateOrder(GateCargo);
		GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection);
		if (TestEqual(TEXT("shots in flight"), Shots()->GetShots().Num(), 1))
		{
			TestEqual(TEXT("duration"), Shots()->GetShots()[0].DurationS, ShotDurationS, KINDA_SMALL_NUMBER);
		}

		Shots()->Advance(ShotDurationS * 0.5f);
		TestEqual(TEXT("no delivery half way"), CountFacts(DeliveryTags::CargoDelivered), 0);
		TestEqual(TEXT("no score half way"), PendingScoreDeliveries(), 0);
		ExpectState(TEXT("carrying half way"), Id, EOrderState::Carrying);
		if (TestEqual(TEXT("still in flight"), Shots()->GetShots().Num(), 1))
		{
			TestEqual(TEXT("alpha half way"), Shots()->GetShots()[0].GetAlpha(), 0.5f, KINDA_SMALL_NUMBER);
		}

		Shots()->Advance(ShotDurationS * 0.6f);
		TestEqual(TEXT("delivered once the time is up"), CountFacts(DeliveryTags::CargoDelivered), 1);
		TestEqual(TEXT("scored once the time is up"), PendingScoreDeliveries(), 1);
		TestEqual(TEXT("no shot left"), Shots()->GetShots().Num(), 0);

		Shots()->Advance(ShotDurationS * 5.f);
		TestEqual(TEXT("delivered only once"), CountFacts(DeliveryTags::CargoDelivered), 1);
	});

	It("launches a seed order at a gate only once its rule can deliver", [this]()
	{
		if (!Ship || !TargetPlanet)
		{
			return;
		}
		USeedRule* Template = NewObject<USeedRule>(GateCargo);
		Template->RequiredCargoCount = 1;
		GateCargo->RuleTemplate = Template;
		const FOrderId Id = AddCarryingGateOrder(GateCargo);
		UCargoRule* Rule = Board()->FindOrder(Id)->GetRule();
		UDeliveryRouterComponent* Router = GameState->GetDeliveryRouter();

		TestFalse(TEXT("no launch before the rule is met"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
		TestEqual(TEXT("no shot"), Shots()->GetShots().Num(), 0);
		TestEqual(TEXT("no shot id"), Board()->FindOrder(Id)->GetActiveShotId(), uint64{ 0 });
		ExpectState(TEXT("still carrying"), Id, EOrderState::Carrying);

		Rule->NotifyCargoReceived();
		TestTrue(TEXT("launched once met"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
		Shots()->Advance(ShotDurationS + 0.1f);
		TestEqual(TEXT("delivered"), CountFacts(DeliveryTags::CargoDelivered), 1);
		TestNull(TEXT("order removed"), Board()->FindOrder(Id));
	});

	Describe("dual-route delivery", [this]()
	{
		It("serves direct arrival only at the target with the cargo on the reporting ship", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			UDeliveryRouterComponent* Router = GameState->GetDeliveryRouter();
			APawn* OtherShip = World->SpawnActor<APawn>(APawn::StaticClass(), FTransform::Identity);
			TestNotNull(TEXT("other ship fixture"), OtherShip);
			TestFalse(TEXT("other ship"), Router->ReportShipArrival(OtherShip, Id, TargetPlace));
			TestFalse(TEXT("wrong place"), Router->ReportShipArrival(Ship, Id, PickupPlace));
			TestFalse(TEXT("impact before launch"), Router->ReportCargoImpact(Ship, Id, TargetPlace, GateLocation));
			bool bDuplicateAccepted = false;
			const FDelegateHandle DuplicateListener = GameState->GetDeliveryEvents()->OnFact.AddLambda([&](const FDeliveryFact& Fact)
			{
				if (Fact.Type == DeliveryTags::CargoDelivered)
				{
					TestEqual(TEXT("direct route"), Fact.DeliveryMethod, EDestinationKind::ShipArrival);
					TestNotNull(TEXT("order available during delivery"), Board()->FindOrder(Id));
					bDuplicateAccepted = Router->ReportShipArrival(Ship, Id, TargetPlace);
				}
			});
			TestTrue(TEXT("direct delivery"), Router->ReportShipArrival(Ship, Id, TargetPlace));
			GameState->GetDeliveryEvents()->OnFact.Remove(DuplicateListener);
			TestFalse(TEXT("no reentrant delivery"), bDuplicateAccepted);
			TestFalse(TEXT("no launch after delivery"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestEqual(TEXT("delivered once"), CountFacts(DeliveryTags::CargoDelivered), 1);
			TestEqual(TEXT("scored once"), PendingScoreDeliveries(), 1);
			TestNull(TEXT("no cargo left"), Ship->GetCargoHold()->FindItemOfOrder(Id));
		});

		It("locks out arrival and reported impacts until the actual shot lands", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			UDeliveryRouterComponent* Router = GameState->GetDeliveryRouter();
			TestTrue(TEXT("launch"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestNull(TEXT("unloaded on launch"), Ship->GetCargoHold()->FindItemOfOrder(Id));
			TestFalse(TEXT("no second launch"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestFalse(TEXT("no direct arrival"), Router->ReportShipArrival(Ship, Id, TargetPlace));
			TestFalse(TEXT("no impact at another place"), Router->ReportCargoImpact(Ship, Id, PickupPlace, GateLocation));
			TestFalse(TEXT("manual impact cannot settle"), Router->ReportCargoImpact(Ship, Id, TargetPlace, GateLocation));
			TestEqual(TEXT("no score before impact"), PendingScoreDeliveries(), 0);
			Shots()->Advance(ShotDurationS + 0.1f);
			TestFalse(TEXT("no repeated impact"), Router->ReportCargoImpact(Ship, Id, TargetPlace, GateLocation));
			TestEqual(TEXT("delivered once"), CountFacts(DeliveryTags::CargoDelivered), 1);
			TestEqual(TEXT("scored once"), PendingScoreDeliveries(), 1);
			const FDeliveryFact* Delivered = Facts.FindByPredicate([](const FDeliveryFact& Fact)
			{
				return Fact.Type == DeliveryTags::CargoDelivered;
			});
			if (TestNotNull(TEXT("delivered fact"), Delivered))
			{
				TestEqual(TEXT("gate route"), Delivered->DeliveryMethod, EDestinationKind::GateShot);
				TestEqual(TEXT("impact at target"), Delivered->Location, TargetPlanet->GetActorLocation());
			}
		});

		It("restores both route choices when a launch is cancelled by a reset", [this]()
		{
			if (!Ship)
			{
				return;
			}
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			UDeliveryRouterComponent* Router = GameState->GetDeliveryRouter();
			TestTrue(TEXT("launch"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
			Ship->OnReset.Broadcast();
			ExpectState(TEXT("reoffered"), Id, EOrderState::Offered);
			TestTrue(TEXT("pickup again"), Board()->TryPickup(Id, Ship));
			Shots()->Advance(ShotDurationS + 0.1f);
			TestFalse(TEXT("stale impact"), Router->ReportCargoImpact(Ship, Id, TargetPlace, GateLocation));
			TestEqual(TEXT("no score from cancelled shot"), PendingScoreDeliveries(), 0);
			TestTrue(TEXT("direct route after reset"), Router->ReportShipArrival(Ship, Id, TargetPlace));
		});

		It("keeps newly picked up cargo when a launch listener resets and picks up again", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			GameState->DispatchBeginPlay();
			GameState->GetGameRoundClock()->BeginRoundForTest(true, 0.f);
			GateCargo->RuleTemplate = NewObject<UMinSpeedRule>(GateCargo);
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			const UCargoHoldComponent* Hold = Ship->GetCargoHold();
			const FCargoItem* Original = Hold->FindItemOfOrder(Id);
			if (!TestNotNull(TEXT("original cargo"), Original))
			{
				return;
			}
			const FCargoItemId OriginalId = Original->Id;
			const UOrderRuleComponent* Rules = GameState->FindComponentByClass<UOrderRuleComponent>();
			if (!TestNotNull(TEXT("order rules"), Rules))
			{
				return;
			}
			UDeliveryEventsComponent* Events = GameState->GetDeliveryEvents();
			bool bRePicked = false;
			// Native multicast delegates visit the most recently added listener first.
			const FDelegateHandle ResetListener = Events->OnFact.AddLambda([&](const FDeliveryFact& Fact)
			{
				if (Fact.Type == DeliveryTags::CargoLaunched && Fact.OrderId == Id)
				{
					TestNotNull(TEXT("rule listener has not processed the launch"), Rules->FindCarriedRule(*Ship));
					Ship->OnReset.Broadcast();
					bRePicked = Board()->TryPickup(Id, Ship);
				}
			});
			UDeliveryRouterComponent* Router = GameState->GetDeliveryRouter();
			TestTrue(TEXT("launch"), Router->ReportGatePass(Ship, GateLocation, LaunchDirection));
			Events->OnFact.Remove(ResetListener);
			TestTrue(TEXT("picked up during the launch callback"), bRePicked);
			ExpectState(TEXT("carrying the new item"), Id, EOrderState::Carrying);
			TestEqual(TEXT("cancelled shot removed"), Shots()->GetShots().Num(), 0);
			const FCargoItem* Replacement = Hold->FindItemOfOrder(Id);
			if (TestNotNull(TEXT("replacement cargo is still held"), Replacement))
			{
				TestTrue(TEXT("replacement has a new item ID"), Replacement->Id != OriginalId);
			}
			TestNotNull(TEXT("replacement still has a carried rule"), Rules->FindCarriedRule(*Ship));
			bool bHasDropoff = false;
			for (TActorIterator<ADeliverySite> It(World); It; ++It)
			{
				bHasDropoff |= It->GetOrderId() == Id && It->GetPurpose() == EDeliverySitePurpose::Dropoff
					&& !It->IsActorBeingDestroyed();
			}
			TestTrue(TEXT("replacement dropoff is active"), bHasDropoff);
			TestTrue(TEXT("replacement can deliver directly"), Router->ReportShipArrival(Ship, Id, TargetPlace));
		});

		It("cancels and reoffers an in-play shot whose launcher was destroyed", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			GameState->GetGameRoundClock()->BeginRoundForTest(true, 0.f);
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			TestTrue(TEXT("launch"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
			if (!TestEqual(TEXT("shot in flight"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			const TWeakObjectPtr<APawn> Launcher = Shots()->GetShots()[0].Ship;
			TestTrue(TEXT("destroyed launcher"), Ship->Destroy());
			TestFalse(TEXT("launcher weak pointer expired"), Launcher.IsValid());
			int32 Cancelled = 0;
			int32 Undelivered = 0;
			const FDelegateHandle CancellationListener = Shots()->OnShotCancelled.AddLambda([&](const FCargoShot&) { ++Cancelled; });
			const FDelegateHandle LandingListener = Shots()->OnShotLandedUndelivered.AddLambda([&](const FCargoShot&) { ++Undelivered; });
			Shots()->Advance(ShotDurationS + 0.1f);
			Shots()->OnShotCancelled.Remove(CancellationListener);
			Shots()->OnShotLandedUndelivered.Remove(LandingListener);

			ExpectState(TEXT("reoffered"), Id, EOrderState::Offered);
			TestEqual(TEXT("shot removed"), Shots()->GetShots().Num(), 0);
			TestEqual(TEXT("one cancellation"), Cancelled, 1);
			TestEqual(TEXT("no undelivered landing effect"), Undelivered, 0);
			TestEqual(TEXT("one dropped event"), CountFacts(DeliveryTags::CargoDropped), 1);
			TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
		});

		It("reoffers the order without delivery when its target disappears in flight", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			TestTrue(TEXT("launch"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestTrue(TEXT("target destroyed"), TargetPlanet->Destroy());
			Shots()->Advance(ShotDurationS + 0.1f);
			ExpectState(TEXT("reoffered"), Id, EOrderState::Offered);
			TestEqual(TEXT("no shots left"), Shots()->GetShots().Num(), 0);
			TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
			TestEqual(TEXT("no score"), PendingScoreDeliveries(), 0);
		});

		It("provides a dropoff site while held and dismisses it as soon as the cargo launches", [this]()
		{
			if (!Ship || !TargetPlanet)
			{
				return;
			}
			GameState->DispatchBeginPlay();
			GameState->GetGameRoundClock()->BeginRoundForTest(true, 0.f);
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			TWeakObjectPtr<ADeliverySite> Dropoff;
			for (TActorIterator<ADeliverySite> It(World); It; ++It)
			{
				if (It->GetOrderId() == Id && It->GetPurpose() == EDeliverySitePurpose::Dropoff)
				{
					Dropoff = *It;
					break;
				}
			}
			TestTrue(TEXT("live dropoff site"), Dropoff.IsValid());
			TestTrue(TEXT("launch"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestTrue(TEXT("dropoff site dismissed"), !Dropoff.IsValid() || Dropoff->IsActorBeingDestroyed());
			TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
		});
	});

	It("records the launch direction on the shot as a unit vector", [this]()
	{
		if (!Ship)
		{
			return;
		}
		AddCarryingGateOrder(GateCargo);
		GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection * 3.0);
		if (TestEqual(TEXT("shots in flight"), Shots()->GetShots().Num(), 1))
		{
			const FVector Recorded = Shots()->GetShots()[0].StartDirection;
			TestTrue(*FString::Printf(TEXT("start direction %s"), *Recorded.ToString()), Recorded.Equals(LaunchDirection, 1.e-6));
		}
	});

	It("empties the hold at launch, so the ship can take a new cargo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		AddCarryingGateOrder(GateCargo);
		TestFalse(TEXT("full before the gate"), Ship->GetCargoHold()->CanAccept(GateCargo));
		GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection);
		TestEqual(TEXT("items"), Ship->GetCargoHold()->GetItems().Num(), 0);
		TestTrue(TEXT("accepts a new cargo"), Ship->GetCargoHold()->CanAccept(GateCargo));
		Shots()->Advance(ShotDurationS + 0.1f);
		TestEqual(TEXT("the later delivery leaves the hold alone"), Ship->GetCargoHold()->GetItems().Num(), 0);
	});

	It("cancels the shot on its ship's reset and returns the order to Offered without a delivery", [this]()
	{
		if (!Ship)
		{
			return;
		}
		int32 CancelCount = 0;
		Shots()->OnShotCancelled.AddLambda([&CancelCount](const FCargoShot&) { ++CancelCount; });
		const FOrderId Id = AddCarryingGateOrder(GateCargo);
		GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection);
		Shots()->Advance(ShotDurationS * 0.5f);

		Ship->OnReset.Broadcast();
		TestEqual(TEXT("cancel notices"), CancelCount, 1);
		TestEqual(TEXT("no shot left"), Shots()->GetShots().Num(), 0);
		ExpectState(TEXT("state"), Id, EOrderState::Offered);
		TestEqual(TEXT("dropped facts"), CountFacts(DeliveryTags::CargoDropped), 1);
		if (Facts.Num() > 0 && TestTrue(TEXT("last fact is the drop"), Facts.Last().Type == DeliveryTags::CargoDropped))
		{
			TestTrue(TEXT("dropped ship"), Facts.Last().Ship.Get() == Ship);
			TestTrue(TEXT("dropped place is the pickup"), Facts.Last().Place == PickupPlace);
		}

		Shots()->Advance(ShotDurationS * 5.f);
		TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
		TestEqual(TEXT("no score"), PendingScoreDeliveries(), 0);
	});

	Describe("at the round's end", [this]()
	{
		It("lands a shot launched before the end without a delivery, and says so once", [this]()
		{
			if (!Ship)
			{
				return;
			}
			int32 UndeliveredLandings = 0;
			Shots()->OnShotLandedUndelivered.AddLambda([&UndeliveredLandings](const FCargoShot&) { ++UndeliveredLandings; });
			AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection);
			UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
			Board()->WithdrawAll();
			TestEqual(TEXT("still in flight after the end"), Shots()->GetShots().Num(), 1);

			Shots()->Advance(ShotDurationS + 0.1f);
			TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
			TestEqual(TEXT("no score"), PendingScoreDeliveries(), 0);
			TestEqual(TEXT("landed"), Shots()->GetShots().Num(), 0);
			TestEqual(TEXT("one undelivered landing"), UndeliveredLandings, 1);
		});

		It("rejects both delivery routes after the end", [this]()
		{
			if (!Ship)
			{
				return;
			}
			const FOrderId Id = AddCarryingGateOrder(GateCargo, EDestinationKind::ShipArrivalOrGateShot);
			UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());

			TestFalse(TEXT("launched"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
			TestFalse(TEXT("arrived"), GameState->GetDeliveryRouter()->ReportShipArrival(Ship, Id, TargetPlace));
			TestEqual(TEXT("no delivery"), CountFacts(DeliveryTags::CargoDelivered), 0);
			TestEqual(TEXT("no score"), PendingScoreDeliveries(), 0);
			TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 0);
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
		});

		It("unloads the hold when the order is withdrawn", [this]()
		{
			if (!Ship)
			{
				return;
			}
			AddCarryingGateOrder(GateCargo);
			Board()->WithdrawAll();
			TestEqual(TEXT("items"), Ship->GetCargoHold()->GetItems().Num(), 0);
		});

		It("dismisses the order's site and spawns no new one when the order is withdrawn", [this]()
		{
			if (!TargetPlanet)
			{
				return;
			}
			const auto CountLiveSites = [this]()
			{
				int32 Count = 0;
				for (TActorIterator<ADeliverySite> It(World); It; ++It)
				{
					Count += It->IsActorBeingDestroyed() ? 0 : 1;
				}
				return Count;
			};
			GameState->DispatchBeginPlay();
			Board()->Add(GateCargo, TargetPlace, DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
			TestEqual(TEXT("pickup site"), CountLiveSites(), 1);
			Board()->WithdrawAll();
			TestEqual(TEXT("sites after the withdrawal"), CountLiveSites(), 0);
		});
	});

	It("launches nothing for a ship without cargo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestFalse(TEXT("launched"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
		TestEqual(TEXT("facts"), Facts.Num(), 0);
		TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 0);
	});

	It("keeps a ShipArrival cargo on the ship", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FOrderId Id = Board()->Add(GateCargo, PickupPlace, DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
		Board()->TryPickup(Id, Ship);
		Facts.Reset();
		TestFalse(TEXT("launched"), GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection));
		TestEqual(TEXT("facts"), Facts.Num(), 0);
		TestNotNull(TEXT("still held"), Ship->GetCargoHold()->FindItemOfOrder(Id));
		ExpectState(TEXT("state"), Id, EOrderState::Carrying);
	});

	It("lands the cargo of a type without ShotMotion at the next advance", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCargoTypeDefinition* PlainCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		PlainCargo->SlotTag = DeliveryTags::CargoSlotSpecial;
		AddCarryingGateOrder(PlainCargo);
		GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, LaunchDirection);
		TestEqual(TEXT("launched, not yet delivered"), CountFacts(DeliveryTags::CargoDelivered), 0);
		Shots()->Advance(0.f);
		TestEqual(TEXT("delivered"), CountFacts(DeliveryTags::CargoDelivered), 1);
	});

	It("drops its shots at EndPlay without touching the board", [this]()
	{
		DeliveryTest::FRound Round = DeliveryTest::SpawnRound(World);
		if (!TestNotNull(TEXT("round shots"), Round.Shots))
		{
			return;
		}
		Round.Shots->GetOwner()->DispatchBeginPlay();
		TArray<FDeliveryFact> RoundFacts;
		Round.Events->OnFact.AddLambda([&RoundFacts](const FDeliveryFact& Fact) { RoundFacts.Add(Fact); });
		const FOrderId Id = Round.Board->Add(GateCargo, PickupPlace, DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
		Round.Board->TryPickup(Id, nullptr);
		Round.Shots->Launch(Id, nullptr, GateCargo, GateLocation, LaunchDirection, TargetPlace);
		RoundFacts.Reset();

		Round.Shots->DestroyComponent();
		TestEqual(TEXT("shots"), Round.Shots->GetShots().Num(), 0);
		TestEqual(TEXT("facts"), RoundFacts.Num(), 0);
		const UDeliveryOrder* Order = Round.Board->FindOrder(Id);
		if (TestNotNull(TEXT("order"), Order))
		{
			TestEqual(TEXT("state"), static_cast<int32>(Order->GetState()), static_cast<int32>(EOrderState::Carrying));
		}
	});

	Describe("UCargoShotMotion", [this]()
	{
		It("flies distance / SpeedCmS between the duration limits", [this]()
		{
			const UCargoShotMotion* Motion = MakeShotMotion(1000.f, 0.5f, 3.f);
			TestEqual(TEXT("in range"), Motion->GetFlightDurationS(2000.0), 2.f, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("near is MinDurationS"), Motion->GetFlightDurationS(100.0), 0.5f, KINDA_SMALL_NUMBER);
			TestEqual(TEXT("far is MaxDurationS"), Motion->GetFlightDurationS(100000.0), 3.f, KINDA_SMALL_NUMBER);
		});

		It("lands at once with the neutral defaults", [this]()
		{
			const UCargoShotMotion* Motion = NewObject<UCargoShotMotion>(GetTransientPackage());
			TestEqual(TEXT("duration"), Motion->GetFlightDurationS(100000.0), 0.f);
		});
	});
}

#endif
