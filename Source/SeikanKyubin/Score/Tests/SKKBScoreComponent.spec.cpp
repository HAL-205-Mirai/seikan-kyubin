#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DefaultPawn.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Score/ScoreComboRules.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/SKKBScoreTuning.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Score/Tests/SKKBScoreTestListener.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBScoreComponentSpec, "SKKB.Score.Component",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;

	USKKBScoreComponent* Score() const
	{
		return Ship ? Ship->GetScoreComponent() : nullptr;
	}

	FSKKBScoreSample Sample(const FVector& LocationCm, float SpeedMs = 0.f) const
	{
		return SKKBScoreTest::MakeSample(LocationCm, SpeedMs);
	}

	/** A sample whose rates and reachable-rate limits the test sets directly. */
	FSKKBScoreSample TurnSample(float YawDeg, float PitchDeg, float TurnRateDeg, float PitchRateDeg,
		float SpeedMs = 20.f) const
	{
		FSKKBScoreSample Out = SKKBScoreTest::MakeSample(FVector::ZeroVector, SpeedMs);
		Out.RatesDeg = FVector(0.0, PitchDeg, YawDeg);
		Out.TurnRateDeg = TurnRateDeg;
		Out.PitchRateDeg = PitchRateDeg;
		return Out;
	}

	void Step(const FSKKBScoreSample& InSample, float Dt)
	{
		if (USKKBScoreComponent* Component = Score())
		{
			Component->StepForTest(InSample, Dt);
		}
	}

	FDeliveryFact MakeFact(const FGameplayTag& Type, APawn* FactShip, FOrderId OrderId) const
	{
		return MakeDeliveryFact(World, Type, FactShip, OrderId, CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")));
	}

	void Contact(AActor* Other)
	{
		if (Ship)
		{
			Ship->OnContact.Broadcast(SKKBScoreTest::MakeContact(Other));
		}
	}

	/** Binds every score delegate to a fresh listener owned by the ship. */
	USKKBScoreTestListener* Listen(USKKBScoreComponent* Component)
	{
		if (!Component || !Ship)
		{
			return nullptr;
		}
		USKKBScoreTestListener* Listener = NewObject<USKKBScoreTestListener>(Ship);
		Component->OnScoreEvent.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreEvent);
		Component->OnScoreSettled.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreSettled);
		Component->OnScoreReset.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreReset);
		return Listener;
	}

END_DEFINE_SPEC(FSKKBScoreComponentSpec)

void FSKKBScoreComponentSpec::Define()
{
	BeforeEach([this]()
	{
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		World = SKKBScoreTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		SKKBScoreTest::InitializeActorsForPlay(World);
		Ship = SKKBScoreTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->DispatchBeginPlay();
		if (USKKBScoreComponent* Component = Score())
		{
			Component->SetTuningForTest(SKKBScoreTest::MakeTestTuning(Ship));
			// BeginPlay queues a reset notice for the HUD's first gather; these tests start with an empty queue.
			Component->TakeNotices();
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		CargoType = nullptr;
	});

	Describe("when play begins", [this]()
	{
		It("queues one reset notice for the HUD's first gather", [this]()
		{
			ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
			USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
			USKKBScoreTestListener* FreshListener = Listen(FreshScore);
			if (!TestNotNull(TEXT("fresh ship"), FreshShip) || !TestNotNull(TEXT("fresh score component"), FreshScore)
				|| !TestNotNull(TEXT("fresh listener"), FreshListener))
			{
				return;
			}
			FreshShip->DispatchBeginPlay();
			TestEqual(TEXT("nothing is broadcast when play begins"), FreshListener->ResetCount, 0);

			const FSKKBScoreDrain StartDrain = FreshScore->TakeNotices();
			if (TestEqual(TEXT("the start notice is the only notice"), StartDrain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the start notice is a reset"),
					static_cast<int32>(StartDrain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			TestEqual(TEXT("the start snapshot has no score"), StartDrain.Snapshot.TotalScore, 0.0, 1e-9);
			TestEqual(TEXT("the start snapshot has no energy"), StartDrain.Snapshot.Energy01, 0.f);
			TestEqual(TEXT("the next drain is empty"), FreshScore->TakeNotices().Notices.Num(), 0);
		});

		It("counts only the event behind the start notice", [this]()
		{
			ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
			USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
			USKKBScoreTestListener* FreshListener = Listen(FreshScore);
			if (!TestNotNull(TEXT("fresh ship"), FreshShip) || !TestNotNull(TEXT("fresh score component"), FreshScore)
				|| !TestNotNull(TEXT("fresh listener"), FreshListener))
			{
				return;
			}
			FreshShip->DispatchBeginPlay();
			FreshScore->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);

			const FSKKBScoreDrain FirstDrain = FreshScore->TakeNotices();
			if (TestEqual(TEXT("the first drain stops at the start reset"), FirstDrain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the first notice is the reset"),
					static_cast<int32>(FirstDrain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			const FSKKBScoreDrain SecondDrain = FreshScore->TakeNotices();
			if (TestEqual(TEXT("the event follows on the next drain"), SecondDrain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the next notice is the event"),
					static_cast<int32>(SecondDrain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Event));
			}
			TestEqual(TEXT("only the event was counted"), FreshScore->GetSnapshot().EventCount, 1);
		});

		It("keeps one reset notice when the ship resets before the first gather", [this]()
		{
			ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
			USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
			USKKBScoreTestListener* FreshListener = Listen(FreshScore);
			if (!TestNotNull(TEXT("fresh ship"), FreshShip) || !TestNotNull(TEXT("fresh score component"), FreshScore)
				|| !TestNotNull(TEXT("fresh listener"), FreshListener))
			{
				return;
			}
			FreshShip->DispatchBeginPlay();
			FreshShip->ResetTo(FreshShip->GetActorTransform());
			TestEqual(TEXT("the ship's reset is broadcast once"), FreshListener->ResetCount, 1);

			const FSKKBScoreDrain ResetDrain = FreshScore->TakeNotices();
			if (TestEqual(TEXT("the reset replaces the start notice"), ResetDrain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the one notice is a reset"),
					static_cast<int32>(ResetDrain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			TestEqual(TEXT("no second reset follows"), FreshScore->TakeNotices().Notices.Num(), 0);
		});
	});

	It("interrupts once for a contact held against a planet", [this]()
	{
		USKKBScoreComponent* Component = Score();
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(1000.0, 0.0, 0.0), 400.f);
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("planet"), Planet)
			|| !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}
		const FSKKBScoreSample Rest = Sample(FVector::ZeroVector);

		// Thirty frames at 1/60 with a contact before each; a new combo opens at frame 10.
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		for (int32 Frame = 0; Frame < 30; ++Frame)
		{
			Contact(Planet);
			Step(Rest, 1.f / 60.f);
			if (Frame == 10)
			{
				Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
			}
		}
		TestEqual(TEXT("one interrupt for the whole hold"), Listener->CountSettles(ESKKBSettleKind::Interrupt), 1);
		TestTrue(TEXT("the combo opened during the hold is still open"), Component->GetSnapshot().bComboActive);

		// The same with long frames, a new combo after the first interrupt.
		Ship->OnReset.Broadcast();
		Listener->Clear();
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		for (int32 Frame = 0; Frame < 3; ++Frame)
		{
			Contact(Planet);
			Step(Rest, 0.5f);
			if (Frame == 0)
			{
				Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
			}
		}
		TestEqual(TEXT("long frames do not re-interrupt"), Listener->CountSettles(ESKKBSettleKind::Interrupt), 1);
		TestTrue(TEXT("the new combo is still open after long frames"), Component->GetSnapshot().bComboActive);

		// 0.3 s without contact, then a contact: not yet a new contact.
		Step(Rest, 0.3f);
		Contact(Planet);
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("0.3 s without contact does not rearm"), Listener->CountSettles(ESKKBSettleKind::Interrupt), 1);

		// 0.4 s without contact, then a contact: a new one.
		Step(Rest, 0.4f);
		Contact(Planet);
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("0.4 s without contact rearms"), Listener->CountSettles(ESKKBSettleKind::Interrupt), 2);
	});

	It("scores nothing during the round opening and drops the contacts it saw", [this]()
	{
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		// A bare ship has no collision sphere, so planet contact logs this; the round opening drops the contacts anyway.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
		USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(1000.0, 0.0, 0.0), 400.f);
		if (!TestNotNull(TEXT("fresh score component"), FreshScore) || !TestNotNull(TEXT("planet"), Planet))
		{
			return;
		}
		FreshShip->DispatchBeginPlay();
		FreshScore->SetTuningForTest(SKKBScoreTest::MakeTestTuning(FreshShip));
		USKKBScoreTestListener* Listener = NewObject<USKKBScoreTestListener>(FreshShip);
		FreshScore->OnScoreEvent.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreEvent);
		FreshScore->OnScoreSettled.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreSettled);
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 5.f);

		FreshScore->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		for (int32 Frame = 0; Frame < 32; ++Frame)
		{
			FreshShip->OnContact.Broadcast(SKKBScoreTest::MakeContact(Planet));
			FreshScore->StepForTest(TurnSample(60.f, 0.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("no sharp turn during the opening"), Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 0);
		TestEqual(TEXT("no interrupt during the opening"), Listener->SettleCount, 0);

		RoundClock->AdvanceForTest(5.f);
		FreshScore->StepForTest(Sample(FVector::ZeroVector), 1.f / 60.f);
		TestEqual(TEXT("a contact of the opening does not interrupt after it"), Listener->SettleCount, 0);
		for (int32 Frame = 0; Frame < 32; ++Frame)
		{
			FreshScore->StepForTest(TurnSample(60.f, 0.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("a sharp turn after the opening"), Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 1);
	});

	It("settles the open combo as a match end when the round ends, and scores nothing after it", [this]()
	{
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
		USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
		if (!TestNotNull(TEXT("fresh score component"), FreshScore))
		{
			return;
		}
		FreshShip->DispatchBeginPlay();
		FreshScore->SetTuningForTest(SKKBScoreTest::MakeTestTuning(FreshShip));
		USKKBScoreTestListener* Listener = NewObject<USKKBScoreTestListener>(FreshShip);
		FreshScore->OnScoreEvent.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreEvent);
		FreshScore->OnScoreSettled.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreSettled);
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);

		FreshScore->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
		TestEqual(TEXT("the open combo settles at the end"), Listener->CountSettles(ESKKBSettleKind::MatchEnd), 1);
		TestFalse(TEXT("no combo after the end"), FreshScore->GetSnapshot().bComboActive);

		for (int32 Frame = 0; Frame < 32; ++Frame)
		{
			FreshScore->StepForTest(TurnSample(60.f, 0.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("no sharp turn after the end"), Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 0);
	});

	It("scores a delivery of the round's last frame in the match end", [this]()
	{
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
		USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
		if (!TestNotNull(TEXT("fresh score component"), FreshScore))
		{
			return;
		}
		FreshShip->DispatchBeginPlay();
		FreshScore->SetTuningForTest(SKKBScoreTest::MakeTestTuning(FreshShip));
		USKKBScoreTestListener* Listener = NewObject<USKKBScoreTestListener>(FreshShip);
		FreshScore->OnScoreEvent.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreEvent);
		FreshScore->OnScoreSettled.AddDynamic(Listener, &USKKBScoreTestListener::OnScoreSettled);
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);

		FreshScore->NotifyDelivery();
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
		TestEqual(TEXT("the delivery scores"), Listener->CountEvents(ESKKBScoreEventKind::Delivery), 1);
		TestEqual(TEXT("its combo settles at the end"), Listener->CountSettles(ESKKBSettleKind::MatchEnd), 1);
		TestEqual(TEXT("nothing left queued"), FreshScore->GetPendingDeliveriesForTest().Num(), 0);
	});

	It("ignores actors that are neither planets nor tagged targets", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		AActor* Other = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		AActor* Tagged = SKKBScoreTest::SpawnTaggedActor(World, FVector(1000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
			|| !TestNotNull(TEXT("other actor"), Other) || !TestNotNull(TEXT("tagged actor"), Tagged))
		{
			return;
		}

		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Contact(Other);
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);
		TestEqual(TEXT("a non-planet contact does not settle"), Listener->SettleCount, 0);

		Contact(Tagged);
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);
		TestEqual(TEXT("a tagged target's contact does not settle"), Listener->SettleCount, 0);
	});

	It("lets a reset beat everything pending", [this]()
	{
		USKKBScoreComponent* Component = Score();
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(1000.0, 0.0, 0.0), 400.f);
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("planet"), Planet)
			|| !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}
		const FSKKBScoreSample Rest = Sample(FVector::ZeroVector);

		// Open a combo, then queue a contact, a delivery and a drift end, and reset over all of them.
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Contact(Planet);
		Component->NotifyDelivery();
		Ship->OnDriftChanged.Broadcast(true);
		Ship->OnReset.Broadcast();
		TestEqual(TEXT("the reset broadcast reached the component"), Listener->ResetCount, 1);
		Listener->Clear();
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("the reset leaves no total score"), Component->GetSnapshot().TotalScore, 0.0, 1e-9);
		TestEqual(TEXT("the reset leaves no events"), Listener->EventCount, 0);
		TestEqual(TEXT("the reset leaves no settles"), Listener->SettleCount, 0);
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			if (TestEqual(TEXT("one notice after the reset and the step"), Drain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the notice is the reset"),
					static_cast<int32>(Drain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			TestEqual(TEXT("the reset snapshot is zero"), Drain.Snapshot.TotalScore, 0.0, 1e-9);
		}

		// A contact just after the reset interrupts: the reset restored the contact timer, so this is a new contact.
		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		Contact(Planet);
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("the first contact after the reset interrupts"),
			Listener->CountSettles(ESKKBSettleKind::Interrupt), 1);

		// A combo stepped after that is not interrupted by anything still pending, and time does not pay the old drift.
		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		Step(Rest, 0.5f);
		TestEqual(TEXT("no interrupt after the reset"), Listener->CountSettles(ESKKBSettleKind::Interrupt), 1);
		TestEqual(TEXT("no drift payout after the reset"), Listener->CountEvents(ESKKBScoreEventKind::Drift), 0);

		// The same through the real ResetTo.
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Contact(Planet);
		Component->NotifyDelivery();
		Ship->OnDriftChanged.Broadcast(true);
		Listener->Clear();
		Ship->ResetTo(Ship->GetActorTransform());
		TestEqual(TEXT("ResetTo broadcast the reset once"), Listener->ResetCount, 1);
		Listener->Clear();
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("ResetTo leaves no total score"), Component->GetSnapshot().TotalScore, 0.0, 1e-9);
		TestEqual(TEXT("ResetTo leaves no events"), Listener->EventCount, 0);
		TestEqual(TEXT("ResetTo leaves no settles"), Listener->SettleCount, 0);
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			if (TestEqual(TEXT("ResetTo leaves one notice"), Drain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the notice is the reset"),
					static_cast<int32>(Drain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
		}

		// Run 1: a combo opened before the next step still does not interrupt.
		Contact(Planet);
		Ship->OnReset.Broadcast();
		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		Listener->Clear();
		Step(Rest, 1.f / 60.f);
		TestEqual(TEXT("a combo opened after the reset does not interrupt"), Listener->SettleCount, 0);

		// Run 2: a drift that ended before the reset does not pay out after it.
		Ship->OnDriftChanged.Broadcast(true);
		Ship->OnReset.Broadcast();
		Listener->Clear();
		Step(Rest, 0.5f);
		Ship->OnDriftChanged.Broadcast(false);
		Step(Rest, 0.5f);
		TestEqual(TEXT("a drift cleared by the reset does not pay"), Listener->CountEvents(ESKKBScoreEventKind::Drift), 0);
	});

	It("feeds deliveries from NotifyDelivery at the next step", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}
		const FSKKBScoreSample Rest = Sample(FVector::ZeroVector);

		Component->NotifyDelivery();
		Component->NotifyDelivery();
		Step(Rest, 1.f / 60.f);
		if (TestEqual(TEXT("two deliveries make two events"), Listener->EventCount, 2))
		{
			TestEqual(TEXT("the first delivery's base"), Listener->EventBases[0], 400.f, 1e-3f);
			TestEqual(TEXT("the second delivery's base"), Listener->EventBases[1], 800.f, 1e-3f);
			TestEqual(TEXT("the first delivery's chain"), Listener->EventChains[0], 1);
			TestEqual(TEXT("the second delivery's chain"), Listener->EventChains[1], 2);
		}

		// At Dt 0 a delivery waits for the next step.
		Ship->OnReset.Broadcast();
		Listener->Clear();
		Component->NotifyDelivery();
		Step(Rest, 0.f);
		TestEqual(TEXT("Dt 0 consumes no delivery"), Listener->EventCount, 0);
		Step(Rest, 1.f / 60.f);
		if (TestEqual(TEXT("the delivery waits for a positive step"), Listener->EventCount, 1))
		{
			TestEqual(TEXT("the delivery's base"), Listener->EventBases[0], 400.f, 1e-3f);
			TestEqual(TEXT("the delivery's chain"), Listener->EventChains[0], 1);
		}
	});

	Describe("on a delivery fact", [this]()
	{
		It("counts one delivery for a Cargo.Delivered fact of its ship, like NotifyDelivery", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 }));
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("one delivery makes one event"), Listener->EventCount, 1))
			{
				TestEqual(TEXT("the delivery's base"), Listener->EventBases[0], 400.f, 1e-3f);
				TestEqual(TEXT("the delivery's chain"), Listener->EventChains[0], 1);
			}
			TestEqual(TEXT("the pool matches one NotifyDelivery"), Component->GetSnapshot().Pool, 400.0, 1e-9);
		});

		It("scales the delivery by its cargo's DeliveryScoreScale and halves it for a failed rule", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("cargo type"), CargoType))
			{
				return;
			}
			CargoType->DeliveryScoreScale = 1.5f;

			FDeliveryFact Failed = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 });
			Failed.RuleResult = ECargoRuleResult::Failed;
			Component->HandleDeliveryFact(Failed);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("one event"), Listener->EventCount, 1))
			{
				TestEqual(TEXT("400 x 1.5 x 0.5"), Listener->EventBases[0], 300.f, 1e-3f);
			}

			FDeliveryFact Achieved = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 2 });
			Achieved.RuleResult = ECargoRuleResult::Achieved;
			Component->HandleDeliveryFact(Achieved);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("two events"), Listener->EventCount, 2))
			{
				TestEqual(TEXT("400 x chain 2 x 1.5"), Listener->EventBases[1], 1200.f, 1e-3f);
			}
		});

		It("applies the gate bonus and the failed-rule penalty independently to each delivery", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("cargo type"), CargoType))
			{
				return;
			}
			CargoType->DeliveryScoreScale = 1.5f;

			FDeliveryFact GateShot = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 });
			GateShot.DeliveryMethod = EDestinationKind::GateShot;
			GateShot.bPerfect = true;
			GateShot.RuleResult = ECargoRuleResult::Achieved;
			Component->HandleDeliveryFact(GateShot);

			FDeliveryFact FailedGateShot = GateShot;
			FailedGateShot.OrderId = FOrderId{ 2 };
			FailedGateShot.RuleResult = ECargoRuleResult::Failed;
			Component->HandleDeliveryFact(FailedGateShot);

			FDeliveryFact ShipArrival = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 3 });
			ShipArrival.RuleResult = ECargoRuleResult::Achieved;
			Component->HandleDeliveryFact(ShipArrival);

			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("one event per delivery"), Listener->EventCount, 3))
			{
				TestEqual(TEXT("gate shot: 400 x 1 x 1.5 x 2"), Listener->EventBases[0], 1200.f, 1e-3f);
				TestEqual(TEXT("failed gate shot: 400 x 2 x 1.5 x 0.5 x 2"), Listener->EventBases[1], 1200.f, 1e-3f);
				TestEqual(TEXT("ship arrival: 400 x 3 x 1.5"), Listener->EventBases[2], 1800.f, 1e-3f);
				TestEqual(TEXT("first chain count"), Listener->EventChains[0], 1);
				TestEqual(TEXT("second chain count"), Listener->EventChains[1], 2);
				TestEqual(TEXT("third chain count"), Listener->EventChains[2], 3);
			}
		});

		It("reports each delivery's outcome in its notice, a failed rule before a perfect delivery", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			const auto Deliver = [this, Component](int32 Id, bool bPerfect, ECargoRuleResult RuleResult)
			{
				FDeliveryFact Fact = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ Id });
				Fact.bPerfect = bPerfect;
				Fact.RuleResult = RuleResult;
				Component->HandleDeliveryFact(Fact);
			};
			Deliver(1, true, ECargoRuleResult::Achieved);
			Deliver(2, true, ECargoRuleResult::Failed);
			Deliver(3, false, ECargoRuleResult::Failed);
			Deliver(4, false, ECargoRuleResult::Achieved);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);

			TArray<EDeliveryOutcome> Outcomes;
			for (const FSKKBScoreNotice& Notice : Component->TakeNotices().Notices)
			{
				if (Notice.Type == FSKKBScoreNotice::EType::Event && Notice.Event.Kind == ESKKBScoreEventKind::Delivery)
				{
					Outcomes.Add(Notice.Event.Outcome);
				}
			}
			TestTrue(TEXT("perfect, failed, failed, normal"), Outcomes == TArray<EDeliveryOutcome>{
				EDeliveryOutcome::Perfect, EDeliveryOutcome::Failed, EDeliveryOutcome::Failed, EDeliveryOutcome::Normal });
		});

		It("reads the gate bonus from the score tuning", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			USKKBScoreTuning* Tuning = SKKBScoreTest::MakeTestTuning(Ship);
			Tuning->Score.GateDeliveryScoreScale = 3.f;
			Component->SetTuningForTest(Tuning);

			FDeliveryFact GateShot = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 });
			GateShot.DeliveryMethod = EDestinationKind::GateShot;
			GateShot.bPerfect = true;
			Component->HandleDeliveryFact(GateShot);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			TestEqual(TEXT("the pool uses the edited gate bonus"), Component->GetSnapshot().Pool, 1200.0, 1e-9);
		});

		It("gives a Max Speed delivery marked perfect the same method scale", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			FDeliveryFact MaxSpeed = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 });
			MaxSpeed.RuleResult = ECargoRuleResult::Achieved;
			MaxSpeed.bPerfect = true;
			Component->HandleDeliveryFact(MaxSpeed);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("one event"), Listener->EventCount, 1))
			{
				TestEqual(TEXT("400 x 1 x 1 x 2"), Listener->EventBases[0], 800.f, 1e-3f);
			}

			FDeliveryFact Ordinary = MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 2 });
			Ordinary.RuleResult = ECargoRuleResult::Achieved;
			Component->HandleDeliveryFact(Ordinary);
			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			if (TestEqual(TEXT("two events"), Listener->EventCount, 2))
			{
				TestEqual(TEXT("400 x 2 x 1"), Listener->EventBases[1], 800.f, 1e-3f);
			}
		});

		It("counts nothing for another pawn or for no ship", [this]()
		{
			USKKBScoreComponent* Component = Score();
			APawn* OtherPawn = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("other pawn"), OtherPawn))
			{
				return;
			}

			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoDelivered, OtherPawn, FOrderId{ 1 }));
			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoDelivered, nullptr, FOrderId{ 2 }));
			TestEqual(TEXT("nothing is queued"), Component->GetPendingDeliveriesForTest().Num(), 0);
		});

		It("counts nothing for another fact type of its ship", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}

			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoPickedUp, Ship, FOrderId{ 1 }));
			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoLaunched, Ship, FOrderId{ 1 }));
			TestEqual(TEXT("nothing is queued"), Component->GetPendingDeliveriesForTest().Num(), 0);
		});

		It("keeps the fact's order and cargo type until the step, and a reset clears them", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}

			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 5 }));
			const TArray<FDeliveryFact>& Pending = Component->GetPendingDeliveriesForTest();
			if (TestEqual(TEXT("one queued delivery"), Pending.Num(), 1))
			{
				TestTrue(TEXT("order"), Pending[0].OrderId == FOrderId{ 5 });
				TestTrue(TEXT("cargo type"), Pending[0].CargoType.Get() == CargoType);
			}

			Step(Sample(FVector::ZeroVector), 1.f / 60.f);
			TestEqual(TEXT("the step consumes the queue"), Pending.Num(), 0);

			Component->HandleDeliveryFact(MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 6 }));
			Ship->OnReset.Broadcast();
			TestEqual(TEXT("a reset clears the queue"), Pending.Num(), 0);
		});

		It("hears Cargo.Delivered from the round's events component", [this]()
		{
			ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("events"), GameState->GetDeliveryEvents()))
			{
				return;
			}
			World->SetGameState(GameState);
			ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
			USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
			if (!TestNotNull(TEXT("fresh score component"), FreshScore))
			{
				return;
			}
			FreshShip->DispatchBeginPlay();

			GameState->GetDeliveryEvents()->Publish(MakeFact(DeliveryTags::CargoDelivered, Ship, FOrderId{ 1 }));
			TestEqual(TEXT("another ship's delivery is ignored"), FreshScore->GetPendingDeliveriesForTest().Num(), 0);
			GameState->GetDeliveryEvents()->Publish(MakeFact(DeliveryTags::CargoDelivered, FreshShip, FOrderId{ 2 }));
			TestEqual(TEXT("its own delivery is queued"), FreshScore->GetPendingDeliveriesForTest().Num(), 1);

			static_cast<UActorComponent*>(FreshScore)->EndPlay(EEndPlayReason::Destroyed);
			GameState->GetDeliveryEvents()->Publish(MakeFact(DeliveryTags::CargoDelivered, FreshShip, FOrderId{ 3 }));
			TestEqual(TEXT("it stops listening at EndPlay"), FreshScore->GetPendingDeliveriesForTest().Num(), 1);
		});
	});

	It("times a drift from the ship's OnDriftChanged", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}
		const FSKKBScoreSample Rest = Sample(FVector::ZeroVector);

		Ship->OnDriftChanged.Broadcast(true);
		Step(Rest, 0.5f);
		Step(Rest, 0.5f);
		Ship->OnDriftChanged.Broadcast(false);
		Step(Rest, 1.f / 60.f);

		if (TestEqual(TEXT("one drift event"), Listener->CountEvents(ESKKBScoreEventKind::Drift), 1))
		{
			TestEqual(TEXT("the drift pays per second"), Listener->EventBases[0], 50.f, 1e-3f);
		}
	});

	It("reads the turn amount and the reachable turn rate", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}
		const FVector Origin = FVector::ZeroVector;

		// Yaw at the reachable limit: 1 deg per step, so a sharp turn at step 30.
		for (int32 Index = 0; Index < 28; ++Index)
		{
			Step(TurnSample(60.f, 0.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("no sharp turn by step 28"), Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 0);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Step(TurnSample(60.f, 0.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("exactly one sharp turn by step 32"), Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 1);

		// Pitch at its own limit reaches the ratio too.
		Ship->OnReset.Broadcast();
		Listener->Clear();
		for (int32 Index = 0; Index < 32; ++Index)
		{
			Step(TurnSample(0.f, 65.f, 60.f, 65.f), 1.f / 60.f);
		}
		TestEqual(TEXT("pitch at the pitch limit makes one sharp turn"),
			Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 1);

		// Yaw and pitch add their angles: 1 deg per step at 30 + 30 deg/s with 30 deg/s limits.
		Ship->OnReset.Broadcast();
		Listener->Clear();
		for (int32 Index = 0; Index < 32; ++Index)
		{
			Step(TurnSample(30.f, 30.f, 30.f, 30.f), 1.f / 60.f);
		}
		TestEqual(TEXT("yaw and pitch share their angles"),
			Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 1);

		// A zero limit is a ratio of zero, not a free pass.
		Ship->OnReset.Broadcast();
		Listener->Clear();
		for (int32 Index = 0; Index < 32; ++Index)
		{
			Step(TurnSample(60.f, 0.f, 0.f, 0.f), 1.f / 60.f);
		}
		TestEqual(TEXT("a zero limit cannot make a sharp turn"),
			Listener->CountEvents(ESKKBScoreEventKind::SharpTurn), 0);
	});

	It("settles the match on demand", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		Component->SettleMatchEnd();
		TestEqual(TEXT("the open combo settles at once"), Listener->CountSettles(ESKKBSettleKind::MatchEnd), 1);
		if (Listener->SettleScores.Num() == 1)
		{
			TestEqual(TEXT("the settle pays pool times mult"), Listener->SettleScores[0], 125.0, 1e-9);
		}
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			if (TestEqual(TEXT("the event and the settle are queued"), Drain.Notices.Num(), 2))
			{
				TestEqual(TEXT("the settle is last"),
					static_cast<int32>(Drain.Notices[1].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Settle));
			}
			TestEqual(TEXT("the drain carries the settled total"), Drain.Snapshot.TotalScore, 125.0, 1e-9);
		}

		Component->SettleMatchEnd();
		TestEqual(TEXT("a closed combo does not settle again"), Listener->SettleCount, 1);
		TestEqual(TEXT("a closed combo queues nothing"), Component->TakeNotices().Notices.Num(), 0);
	});

	It("records the best settle in the snapshot", [this]()
	{
		USKKBScoreComponent* RecordComponent = Score();
		if (!TestNotNull(TEXT("score component"), RecordComponent))
		{
			return;
		}

		RecordComponent->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		TestEqual(TEXT("an unsettled combo has no best"), RecordComponent->GetSnapshot().BestComboScore, 0.0, 1e-9);

		RecordComponent->SettleForDebug(ESKKBSettleKind::Auto);
		TestEqual(TEXT("the settle's score becomes the best"), RecordComponent->GetSnapshot().BestComboScore, 250.0,
			1e-9);

		// A second, smaller payout must leave the best alone while the total keeps growing.
		RecordComponent->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		RecordComponent->SettleForDebug(ESKKBSettleKind::Auto);
		const FSKKBScoreSnapshot RecordSnapshot = RecordComponent->GetSnapshot();
		TestEqual(TEXT("the second payout is smaller"), RecordSnapshot.TotalScore - 250.0, 125.0, 1e-9);
		TestEqual(TEXT("the best stays the first payout"), RecordSnapshot.BestComboScore, 250.0, 1e-9);
		TestEqual(TEXT("the total is the sum of both payouts"), RecordSnapshot.TotalScore, 375.0, 1e-9);
	});

	It("publishes a step's events with their payloads", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		Component->NotifyDelivery();
		Component->NotifyDelivery();
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);
		if (TestEqual(TEXT("two events"), Listener->EventCount, 2))
		{
			TestEqual(TEXT("the first pool"), Listener->EventPoolsAfter[0], 400.0, 1e-9);
			TestEqual(TEXT("the second pool"), Listener->EventPoolsAfter[1], 1200.0, 1e-9);
			TestEqual(TEXT("the first mult"), Listener->EventMultsAfter[0], 1.5f, 1e-6f);
			TestEqual(TEXT("the second mult"), Listener->EventMultsAfter[1], 2.f, 1e-6f);
			TestEqual(TEXT("the first chain"), Listener->EventChains[0], 1);
			TestEqual(TEXT("the second chain"), Listener->EventChains[1], 2);
		}
	});

	It("runs a listener's match end after the events it is being told", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* First = Listen(Component);
		USKKBScoreTestListener* Second = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("first listener"), First)
			|| !TestNotNull(TEXT("second listener"), Second))
		{
			return;
		}
		First->FirstEventAction = [Component]()
		{
			Component->SettleMatchEnd();
		};

		Component->NotifyDelivery();
		Component->NotifyDelivery();
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);

		for (const USKKBScoreTestListener* Listener : { First, Second })
		{
			if (TestEqual(TEXT("two events and then the settle in order"), Listener->EventOrder.Num(), 3))
			{
				TestEqualSensitive(TEXT("the first event is first"), Listener->EventOrder[0], FString(TEXT("event")));
				TestEqualSensitive(TEXT("the second event is second"), Listener->EventOrder[1], FString(TEXT("event")));
				TestEqualSensitive(TEXT("the settle is last"), Listener->EventOrder[2], FString(TEXT("settle")));
			}
			TestEqual(TEXT("the match end settled once"), Listener->CountSettles(ESKKBSettleKind::MatchEnd), 1);
		}
		if (First->SettleScores.Num() == 1)
		{
			TestEqual(TEXT("the match end pays 1200 times 2"), First->SettleScores[0], 2400.0, 1e-9);
		}
		const FSKKBScoreDrain Drain = Component->TakeNotices();
		if (TestEqual(TEXT("the settle closes the drain"), Drain.Notices.Num(), 3))
		{
			TestEqual(TEXT("the last notice is the settle"),
				static_cast<int32>(Drain.Notices[2].Type),
				static_cast<int32>(FSKKBScoreNotice::EType::Settle));
		}
		TestEqual(TEXT("the settle's snapshot holds the total"), Drain.Snapshot.TotalScore, 2400.0, 1e-9);
	});

	It("runs a listener's reset after the events it is being told and drops nothing into it", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* First = Listen(Component);
		USKKBScoreTestListener* Second = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("first listener"), First)
			|| !TestNotNull(TEXT("second listener"), Second) || !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		ASKKBShipPawn* ResetShip = Ship;
		First->FirstEventAction = [ResetShip]()
		{
			ResetShip->ResetTo(ResetShip->GetActorTransform());
		};

		Component->NotifyDelivery();
		Component->NotifyDelivery();
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);

		for (const USKKBScoreTestListener* Listener : { First, Second })
		{
			if (TestEqual(TEXT("two events and then the reset in order"), Listener->EventOrder.Num(), 3))
			{
				TestEqualSensitive(TEXT("the first event is first"), Listener->EventOrder[0], FString(TEXT("event")));
				TestEqualSensitive(TEXT("the second event is second"), Listener->EventOrder[1], FString(TEXT("event")));
				TestEqualSensitive(TEXT("the reset is last"), Listener->EventOrder[2], FString(TEXT("reset")));
			}
			TestEqual(TEXT("one reset"), Listener->ResetCount, 1);
			TestEqual(TEXT("no settle after the reset wins"), Listener->SettleCount, 0);
		}
		const FSKKBScoreDrain Drain = Component->TakeNotices();
		if (TestEqual(TEXT("only the reset is left"), Drain.Notices.Num(), 1))
		{
			TestEqual(TEXT("the notice is the reset"),
				static_cast<int32>(Drain.Notices[0].Type),
				static_cast<int32>(FSKKBScoreNotice::EType::Reset));
		}
		TestEqual(TEXT("the reset's snapshot is zero"), Drain.Snapshot.TotalScore, 0.0, 1e-9);
		TestEqual(TEXT("the reset's pool is zero"), Drain.Snapshot.Pool, 0.0, 1e-9);
		TestEqual(TEXT("the reset's mult is one"), Drain.Snapshot.Mult, 1.f, 1e-6f);
	});

	It("lets a reset win over a match end asked for in the same publication", [this]()
	{
		USKKBScoreComponent* Component = Score();
		USKKBScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
			|| !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		ASKKBShipPawn* ResetShip = Ship;
		Listener->FirstEventAction = [Component, ResetShip]()
		{
			Component->SettleMatchEnd();
			ResetShip->ResetTo(ResetShip->GetActorTransform());
		};

		Component->NotifyDelivery();
		Component->NotifyDelivery();
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);

		if (TestEqual(TEXT("two events and then the reset"), Listener->EventOrder.Num(), 3))
		{
			TestEqualSensitive(TEXT("the first event is first"), Listener->EventOrder[0], FString(TEXT("event")));
			TestEqualSensitive(TEXT("the second event is second"), Listener->EventOrder[1], FString(TEXT("event")));
			TestEqualSensitive(TEXT("the reset is last"), Listener->EventOrder[2], FString(TEXT("reset")));
		}
		TestEqual(TEXT("one reset"), Listener->ResetCount, 1);
		TestEqual(TEXT("the match end lost to the reset"), Listener->CountSettles(ESKKBSettleKind::MatchEnd), 0);
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			TestEqual(TEXT("only the reset is left"), Drain.Notices.Num(), 1);
			TestEqual(TEXT("the reset's snapshot is zero"), Drain.Snapshot.TotalScore, 0.0, 1e-9);
		}

		// A match end left deferred by the lost race must not fire after the next publication.
		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		TestEqual(TEXT("the next publication does not settle the new combo"),
			Listener->CountSettles(ESKKBSettleKind::MatchEnd), 0);
		TestTrue(TEXT("the new combo is still open"), Component->GetSnapshot().bComboActive);
	});

	It("keeps the queue bounded and coherent", [this]()
	{
		USKKBScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}

		// A hundred event notices and one settle: 64 survive, the oldest non-reset ones dropped.
		for (int32 Index = 0; Index < 100; ++Index)
		{
			Component->NotifyDelivery();
		}
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);
		Component->SettleMatchEnd();
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			if (TestEqual(TEXT("64 notices are kept"), Drain.Notices.Num(), 64))
			{
				TestEqual(TEXT("the oldest kept notice is the 38th event"),
					Drain.Notices[0].Event.Chain, 38);
				TestEqual(TEXT("the newest notice is the settle"),
					static_cast<int32>(Drain.Notices[63].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Settle));
			}
			TestEqual(TEXT("the settle's snapshot carries the total"), Drain.Snapshot.TotalScore, 10100000.0, 1e-6);
		}

		// A reset survives a hundred events after it.
		Ship->OnReset.Broadcast();
		for (int32 Index = 0; Index < 100; ++Index)
		{
			Component->NotifyDelivery();
		}
		Step(Sample(FVector::ZeroVector), 1.f / 60.f);
		{
			const FSKKBScoreDrain FirstDrain = Component->TakeNotices();
			if (TestEqual(TEXT("the reset alone ends the first drain"), FirstDrain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the reset survived the events"),
					static_cast<int32>(FirstDrain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			TestEqual(TEXT("the reset's snapshot is zero"), FirstDrain.Snapshot.TotalScore, 0.0, 1e-9);
			const FSKKBScoreDrain SecondDrain = Component->TakeNotices();
			TestEqual(TEXT("the remaining events wait for the next call"), SecondDrain.Notices.Num(), 63);
		}

		// Each drain ends at its settle and carries that settle's total.
		Ship->OnReset.Broadcast();
		Component->TakeNotices();
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Component->SettleForDebug(ESKKBSettleKind::Auto);
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Component->SettleForDebug(ESKKBSettleKind::Auto);
		{
			const FSKKBScoreDrain FirstDrain = Component->TakeNotices();
			TestEqual(TEXT("the first drain stops at the first settle"), FirstDrain.Notices.Num(), 2);
			TestEqual(TEXT("the first drain's total"), FirstDrain.Snapshot.TotalScore, 250.0, 1e-9);
			TestEqual(TEXT("the first drain's snapshot counts its own settle"), FirstDrain.Snapshot.SettleCount, 1);
			const FSKKBScoreDrain SecondDrain = Component->TakeNotices();
			TestEqual(TEXT("the second drain stops at the second settle"), SecondDrain.Notices.Num(), 2);
			TestEqual(TEXT("the second drain's total"), SecondDrain.Snapshot.TotalScore, 500.0, 1e-9);
		}

		// A reset ahead of a settled combo still ends the first drain.
		Ship->OnReset.Broadcast();
		Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		Component->SettleForDebug(ESKKBSettleKind::Auto);
		{
			const FSKKBScoreDrain Drain = Component->TakeNotices();
			if (TestEqual(TEXT("the reset is the first drain"), Drain.Notices.Num(), 1))
			{
				TestEqual(TEXT("the notice is the reset"),
					static_cast<int32>(Drain.Notices[0].Type),
					static_cast<int32>(FSKKBScoreNotice::EType::Reset));
			}
			TestEqual(TEXT("the reset snapshot is zero"), Drain.Snapshot.TotalScore, 0.0, 1e-9);
		}
	});

	It("falls back on a failed load and applies tuning edits at the next step", [this]()
	{
		USKKBScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		const FSKKBScoreSample Cruise = Sample(FVector::ZeroVector, 10.f);

		// A prior asset whose numbers differ from the defaults, so the fallback check can tell them apart.
		USKKBScoreTuning* Prior = SKKBScoreTest::MakeTestTuning(Ship);
		Prior->Score.MultMax = 2.f;
		Prior->Score.ComboWindowSeconds = 1.f;
		Prior->Score.RateMove = 3.f;
		Component->SetTuningForTest(Prior);

		AddExpectedError(TEXT("Score tuning asset"), EAutomationExpectedMessageFlags::Contains, 1);
		Component->ReloadTuningForTest(
			TSoftObjectPtr<USKKBScoreTuning>(FSoftObjectPath(TEXT("/Game/Score/DoesNotExist.DoesNotExist"))));
		const FSKKBScoreParams Fallback;
		TestEqual(TEXT("the fallback's mult max"), Component->GetSnapshot().MultMax, Fallback.MultMax, 1e-6f);
		TestEqual(TEXT("the fallback's combo window"), Component->GetSnapshot().ComboWindowSeconds,
			Fallback.ComboWindowSeconds, 1e-6f);
		Step(Cruise, 1.f);
		TestEqual(TEXT("the fallback's flight rate"), Component->GetSnapshot().TotalScore,
			static_cast<double>(Fallback.RateMove), 1e-6);

		// An edit to the asset applies on the next step, without a reload.
		USKKBScoreTuning* Tuning = SKKBScoreTest::MakeTestTuning(Ship);
		Tuning->Score.RateMove = 7.f;
		Component->SetTuningForTest(Tuning);
		const double Before = Component->GetSnapshot().TotalScore;
		Step(Cruise, 1.f);
		TestEqual(TEXT("RateMove 7 scores 7 a second"), Component->GetSnapshot().TotalScore - Before, 7.0, 1e-6);

		Tuning->Score.RateMove = 9.f;
		const double BeforeEdit = Component->GetSnapshot().TotalScore;
		Step(Cruise, 1.f);
		TestEqual(TEXT("RateMove 9 applies next step"), Component->GetSnapshot().TotalScore - BeforeEdit, 9.0, 1e-6);
	});

	It("is set up right on the ship", [this]()
	{
		USKKBScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}

		TestTrue(TEXT("the component can tick"), Component->PrimaryComponentTick.bCanEverTick);
		TestFalse(TEXT("the component does not tick while paused"), Component->PrimaryComponentTick.bTickEvenWhenPaused);
		const bool bOwnerPrerequisite = Component->PrimaryComponentTick.GetPrerequisites().ContainsByPredicate(
			[this](const FTickPrerequisite& Prerequisite)
			{
				return Prerequisite.PrerequisiteTickFunction == &Ship->PrimaryActorTick;
			});
		TestTrue(TEXT("the owner's tick is a prerequisite"), bOwnerPrerequisite);

		USKKBScoreTuning* Loaded = Component->GetTuningAssetForTest().LoadSynchronous();
		TestNotNull(TEXT("the real tuning asset loads"), Loaded);

		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			ASKKBShipPawn* BlueprintShip = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
			if (TestNotNull(TEXT("a ship spawned from BP_SKKBShip"), BlueprintShip))
			{
				USKKBScoreComponent* BlueprintComponent = BlueprintShip->GetScoreComponent();
				if (TestNotNull(TEXT("the Blueprint ship owns a score component"), BlueprintComponent))
				{
					TestTrue(TEXT("the Blueprint ship's score component is registered"),
						BlueprintComponent->IsRegistered());
				}
			}
		}

		AddExpectedMessage(TEXT("not an ASKKBShipPawn"), ELogVerbosity::Warning,
			EAutomationExpectedMessageFlags::Contains, 1, /*IsRegex=*/false);
		AActor* Other = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		if (TestNotNull(TEXT("another actor"), Other))
		{
			USKKBScoreComponent* WrongOwner = NewObject<USKKBScoreComponent>(Other);
			WrongOwner->RegisterComponent();
			Other->DispatchBeginPlay();
			TestFalse(TEXT("a component on another actor does not tick"), WrongOwner->IsComponentTickEnabled());
			TestEqual(TEXT("a component on another actor queues nothing"), WrongOwner->TakeNotices().Notices.Num(), 0);
		}
	});

	Describe("after the near-miss detector (Task 2)", [this]()
	{
		It("latches a tagged target the ship touched, so a pass by it scores nothing", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			float BoundsRadiusCm = 0.f;
			AActor* Tagged = SKKBScoreTest::SpawnTaggedSphere(World,
				FVector(0.0, 0.0, 0.0), FVector(0.0, 400.0, 0.0), BoundsRadiusCm);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("tagged sphere actor"), Tagged) || !TestTrue(TEXT("bounds radius"), BoundsRadiusCm > 0.f))
			{
				return;
			}
			const FVector EndCm(200.0, 0.0, 0.0);

			// Prime the previous position, then touch the target and pass through its band.
			Step(Sample(FVector(-200.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Contact(Tagged);
			Step(Sample(FVector(0.0, 0.0, 0.0), 40.f), 0.5f);
			Step(Sample(EndCm, 40.f), 0.5f);
			TestEqual(TEXT("the latched target scores nothing"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 0);
		});

		It("scores a pass by a planet after a reset", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(0.0, 700.0, 0.0), 400.f);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}

			// A contact, then the reset, then a valid pass by the same planet.
			Step(Sample(FVector(-400.0, 0.0, 0.0), 30.f), 0.25f);
			Contact(Planet);
			Ship->OnReset.Broadcast();
			Step(Sample(FVector(-400.0, 0.0, 0.0), 30.f), 0.25f);
			Step(Sample(FVector(350.0, 0.0, 0.0), 30.f), 0.25f);
			TestEqual(TEXT("the pass after the reset scores once"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);
		});

		It("does not sweep a jump, and sweeps the same segment at a matching speed", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			const FVector PlanetLocationCm(0.0, 700.0, 0.0);
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, PlanetLocationCm, 400.f);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			TestTrue(TEXT("the planet stays where it was put"),
				Planet->GetActorLocation().Equals(PlanetLocationCm, 1.0));

			const FVector BeforeCm(-50000.0, 0.0, 0.0);
			const FVector AfterCm(50000.0, 0.0, 0.0);
			const float Frame = 1.f / 60.f;

			// Prime, then a 1000 m jump past the planet at 40 m/s: no sweep.
			Step(Sample(BeforeCm, 40.f), Frame);
			Step(Sample(AfterCm, 40.f), Frame);
			TestEqual(TEXT("the jump does not score"), Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 0);

			// The same segment with a speed that matches its length: swept and scored.
			Step(Sample(BeforeCm, 40.f), Frame);
			Step(Sample(AfterCm, 35000.f), Frame);
			TestEqual(TEXT("the matching-speed segment scores once"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);

			// The first step after a reset is never swept, even across the planet at a matching speed. The step
			// before the reset leaves the previous position at BeforeCm, so only forgetting it keeps this clean.
			Step(Sample(BeforeCm, 40.f), Frame);
			Ship->OnReset.Broadcast();
			Listener->Clear();
			Step(Sample(AfterCm, 35000.f), Frame);
			TestEqual(TEXT("the first step after a reset is not swept"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 0);

			// A contact in that first step still latches, so the next in-band step scores nothing.
			Ship->OnReset.Broadcast();
			Listener->Clear();
			Contact(Planet);
			Step(Sample(FVector(-100.0, 0.0, 0.0), 40.f), Frame);
			Step(Sample(FVector(100.0, 0.0, 0.0), 40.f), 0.1f);
			TestEqual(TEXT("the latched planet scores nothing on the next pass"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 0);
		});

		It("scores a real pass by a planet", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(0.0, 700.0, 0.0), 400.f);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}

			// Clearance 7 - 1 - 4 = 2 m: one near miss at speed 40.
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			if (TestEqual(TEXT("the pass by the planet scores once"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1))
			{
				TestEqual(TEXT("the near miss's base"), Listener->EventBases[0], 200.f, 1e-3f);
			}
		});

		It("measures a star from its body radius, not its wider glow", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			AStar* Star = SKKBScoreTest::SpawnScoreTestStar(World, FVector(0.0, 700.0, 0.0), 400.f);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("star"), Star))
			{
				return;
			}
			UStaticMeshComponent* Glow = NewObject<UStaticMeshComponent>(Star);
			Glow->SetStaticMesh(SKKBScoreTest::LoadEngineSphere());
			Glow->SetupAttachment(Star->GetRootComponent());
			Glow->SetRelativeScale3D(FVector(6.f * Star->Scale));
			Glow->RegisterComponent();

			// Clearance 7 - 1 - 4 = 2 m from the body; the 24 m glow would put the ship inside.
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			if (TestEqual(TEXT("the pass by the star scores once"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1))
			{
				TestEqual(TEXT("the near miss's base"), Listener->EventBases[0], 200.f, 1e-3f);
			}
		});

		It("measures a tagged body's clearance from its bounds origin", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			// The bounds origin is 4 m off the path while the actor's pivot sits on it: 4 - 1 - 0.5 = 2.5 m.
			float BoundsRadiusCm = 0.f;
			AActor* Tagged = SKKBScoreTest::SpawnTaggedSphere(World,
				FVector(0.0, 0.0, 0.0), FVector(0.0, 400.0, 0.0), BoundsRadiusCm);
			if (!TestNotNull(TEXT("tagged sphere actor"), Tagged) || !TestTrue(TEXT("bounds radius"), BoundsRadiusCm > 0.f))
			{
				return;
			}
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			if (TestEqual(TEXT("the pass measured from the bounds origin scores once"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1))
			{
				TestEqual(TEXT("the near miss's base"), Listener->EventBases[0], 200.f, 1e-3f);
			}
		});

		It("forgets the latch of a tagged target that is destroyed or untagged", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			float BoundsRadiusCm = 0.f;
			AActor* Destroyed = SKKBScoreTest::SpawnTaggedSphere(World, FVector::ZeroVector, FVector(0.0, 400.0, 0.0), BoundsRadiusCm);
			AActor* Untagged = SKKBScoreTest::SpawnTaggedSphere(World, FVector::ZeroVector, FVector(0.0, -400.0, 0.0), BoundsRadiusCm);
			if (!TestNotNull(TEXT("target to destroy"), Destroyed) || !TestNotNull(TEXT("target to untag"), Untagged))
			{
				return;
			}
			const int32 DestroyedId = Destroyed->GetUniqueID();
			const int32 UntaggedId = Untagged->GetUniqueID();

			// One pass between the two, then both leave the list before a later step could free their latches.
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			TestEqual(TEXT("the pass scores both"), Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 2);
			TestTrue(TEXT("the pass latches one"), Component->GetLatchedBodyIdsForTest().Contains(DestroyedId));
			TestTrue(TEXT("the pass latches the other"), Component->GetLatchedBodyIdsForTest().Contains(UntaggedId));

			// The spec's bare world has no world context, which DestroyActor warns about.
			AddExpectedMessage(TEXT("World has no context"), ELogVerbosity::Warning,
				EAutomationExpectedMessageFlags::Contains, 1);
			Destroyed->Destroy();
			Untagged->Tags.Remove(SKKBScoreTags::NearMissTarget);
			Step(Sample(FVector(1000.0, 0.0, 0.0)), 1.f);
			TestFalse(TEXT("a destroyed target's latch goes at the next scan"),
				Component->GetLatchedBodyIdsForTest().Contains(DestroyedId));
			TestFalse(TEXT("an untagged target's latch goes at the next scan"),
				Component->GetLatchedBodyIdsForTest().Contains(UntaggedId));
		});

		It("neither latches a live body nor frees a latched one at a scan", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(0.0, 700.0, 0.0), 400.f);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener)
				|| !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}

			// The planet is 7 m off the path: 7.2 m clear at x = -10 m, 3.6 m at x = -5 m, 2 m at x = 0.
			Step(Sample(FVector(-2000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 0.25f);

			// This step's scan lands with the ship inside the 4.5 m rearm distance, approaching but not yet in the band.
			Step(Sample(FVector(-500.0, 0.0, 0.0), 40.f), 0.76f);
			TestFalse(TEXT("the scan does not latch a body it was given no reason to"),
				Component->GetLatchedBodyIdsForTest().Contains(Planet->GetUniqueID()));

			Step(Sample(FVector(500.0, 0.0, 0.0), 40.f), 0.25f);
			TestEqual(TEXT("so the pass that follows still scores"), Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);

			// A scan with the ship still in the band keeps that latch, so the same pass cannot score twice.
			Step(Sample(FVector(-500.0, 0.0, 0.0), 40.f), 1.f);
			TestEqual(TEXT("and a scan during the pass does not score it again"),
				Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);
		});

		It("measures a tagged body from the primitive its last scan chose", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			float BoundsRadiusCm = 0.f;
			AActor* Tagged = SKKBScoreTest::SpawnTaggedSphere(World, FVector::ZeroVector, FVector(0.0, 400.0, 0.0), BoundsRadiusCm);
			if (!TestNotNull(TEXT("tagged sphere actor"), Tagged))
			{
				return;
			}
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);

			// A larger primitive far off the path, added after the scan: the pass is still measured from the old one.
			UStaticMeshComponent* Larger = SKKBScoreTest::AddTaggedSphereMesh(Tagged, FVector(0.0, 10000.0, 0.0), 3.f);
			if (!TestNotNull(TEXT("larger primitive"), Larger))
			{
				return;
			}
			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			TestEqual(TEXT("between scans the chosen primitive stays"), Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);
			TestTrue(TEXT("the pass latched it"), Component->GetLatchedBodyIdsForTest().Contains(Tagged->GetUniqueID()));

			// The next scan chooses the larger one, 100 m away. Back abreast of the small one, 2.5 m clear, only that
			// choice frees the latch.
			Step(Sample(FVector::ZeroVector, 40.f), 0.5f);
			TestFalse(TEXT("the next scan chooses the largest"), Component->GetLatchedBodyIdsForTest().Contains(Tagged->GetUniqueID()));
		});

		It("falls back to the largest primitive left when the chosen one is destroyed", [this]()
		{
			USKKBScoreComponent* Component = Score();
			USKKBScoreTestListener* Listener = Listen(Component);
			if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
			{
				return;
			}

			// The scan chooses the large sphere 100 m away; destroying it leaves only the one 4 m off the path.
			float BoundsRadiusCm = 0.f;
			AActor* Tagged = SKKBScoreTest::SpawnTaggedSphere(World, FVector::ZeroVector, FVector(0.0, 400.0, 0.0), BoundsRadiusCm);
			UStaticMeshComponent* Larger = SKKBScoreTest::AddTaggedSphereMesh(Tagged, FVector(0.0, 10000.0, 0.0), 3.f);
			if (!TestNotNull(TEXT("tagged sphere actor"), Tagged) || !TestNotNull(TEXT("larger primitive"), Larger))
			{
				return;
			}
			Step(Sample(FVector(-1000.0, 0.0, 0.0), 40.f), 1.f / 60.f);
			Larger->DestroyComponent();

			Step(Sample(FVector(1000.0, 0.0, 0.0), 40.f), 0.5f);
			TestEqual(TEXT("the pass is measured from what is left"), Listener->CountEvents(ESKKBScoreEventKind::NearMiss), 1);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
