#include "Misc/AutomationTest.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoRing.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Flow/SKKBRoundActions.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameRound/GameRoundClockComponent.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "Components/SphereComponent.h"
#include "HAL/IConsoleManager.h"
#include "Progression/SKKBProgressionComponent.h"
#include "TimerManager.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBRoundResetSpec, "SKKB.GameRound.Reset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	AViewFlowDirector* Director = nullptr;
	IConsoleVariable* BootToStart = nullptr;
	int32 BootToStartBefore = 0;
	const FVector SpawnLocation = FVector(5000.0, 0.0, 0.0);

	/** A director with a Flow asset, not begun; viewflow.BootToStart decides whether it will run. */
	void SpawnDirector(int32 BootToStartValue)
	{
		BootToStart->Set(BootToStartValue, ECVF_SetByCode);
		Director = World->SpawnActor<AViewFlowDirector>(AViewFlowDirector::StaticClass(), FTransform::Identity);
		Director->Flow = NewObject<UViewFlowAsset>(Director);
		FViewFlowView& Gameplay = Director->Flow->Views.AddDefaulted_GetRef();
		Gameplay.Id = TEXT("gameplay");
		Gameplay.NextView = TEXT("ending");
		Director->Flow->Views.AddDefaulted_GetRef().Id = TEXT("ending");
	}

	/** The game state and player 0's ship, both begun, the ship spawned at SpawnLocation. */
	bool SpawnPlayWorld()
	{
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(SpawnLocation));
		if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("ship"), Ship))
		{
			return false;
		}
		World->SetGameState(GameState);
		Ship->CargoRingClass = ACargoRing::StaticClass();
		World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity)->Possess(Ship);
		Ship->DispatchBeginPlay();
		GameState->DispatchBeginPlay();
		return true;
	}

END_DEFINE_SPEC(FSKKBRoundResetSpec)

void FSKKBRoundResetSpec::Define()
{
	BeforeEach([this]()
	{
		BootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		TestNotNull(TEXT("viewflow.BootToStart"), BootToStart);
		BootToStartBefore = BootToStart ? BootToStart->GetInt() : 0;
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (TestNotNull(TEXT("world"), World))
		{
			World->InitializeActorsForPlay(FURL());
		}
	});

	AfterEach([this]()
	{
		if (BootToStart)
		{
			BootToStart->Set(BootToStartBefore, ECVF_SetByCode);
		}
		if (World)
		{
			if (AWorldSettings* WorldSettings = World->GetWorldSettings())
			{
				WorldSettings->SetTimeDilation(1.f);
			}
			World->DestroyWorld(false);
		}
		World = nullptr;
		GameState = nullptr;
		Ship = nullptr;
		Director = nullptr;
	});

	Describe("BeginPlay", [this]()
	{
		It("waits for the flow when a ViewFlow director will run", [this]()
		{
			SpawnDirector(1);
			if (SpawnPlayWorld())
			{
				TestTrue(TEXT("waiting"), GameState->GetGameRoundClock()->IsWaitingForRound());
			}
		});

		It("begins the round with no opening and no countdown when no ViewFlow director will run", [this]()
		{
			SpawnDirector(0);
			if (SpawnPlayWorld())
			{
				const UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
				TestFalse(TEXT("not waiting"), RoundClock->IsWaitingForRound());
				TestFalse(TEXT("no opening"), RoundClock->IsIntroPlaying());
				TestFalse(TEXT("no countdown"), RoundClock->IsRunning());
				TestTrue(TEXT("in play"), RoundClock->IsInPlay());
			}
		});
	});

	It("goes on to the flow's next view once the round's closing has played", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 0.1f);
		TestTrue(TEXT("ended"), RoundClock->HasEnded());
		TestFalse(TEXT("no transition while the closing plays"), Director->IsTransitioning());

		// A timer set before the frame's tick starts at the end of that tick, and the manager ticks once per frame.
		FTimerManager& Timers = World->GetTimerManager();
		Timers.Tick(0.f);
		++GFrameCounter;
		Timers.Tick(GetDefault<USKKBGameRoundSettings>()->EndingViewDelayS - 0.1f);
		TestFalse(TEXT("no transition before the delay"), Director->IsTransitioning());
		++GFrameCounter;
		Timers.Tick(0.2f);
		TestTrue(TEXT("transition after the closing"), Director->IsTransitioning());
		TestTrue(TEXT("to the gameplay view's Next View"), Director->GetTargetView() == TEXT("ending"));
	});

	It("drops the pending ending view when the round is reset during the closing", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);
		RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 0.1f);
		GameState->ResetRound();

		FTimerManager& Timers = World->GetTimerManager();
		Timers.Tick(0.f);
		++GFrameCounter;
		Timers.Tick(GetDefault<USKKBGameRoundSettings>()->EndingViewDelayS + 0.1f);
		TestFalse(TEXT("no transition after the reset"), Director->IsTransitioning());
	});

	It("resets the round and begins the next one through the flow's round actions", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		FViewFlowActionContext Context;
		Context.Director = Director;
		Context.Subject = Ship;
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);
		Ship->SetActorLocation(FVector(-8000.0, 3000.0, 500.0));

		NewObject<USKKBResetRoundAction>(Director)->Execute(Context);
		TestTrue(TEXT("waiting after the reset action"), RoundClock->IsWaitingForRound());
		TestTrue(TEXT("ship at its spawn"), Ship->GetActorLocation().Equals(SpawnLocation, 1.0));

		NewObject<USKKBBeginRoundAction>(Director)->Execute(Context);
		TestFalse(TEXT("not waiting after the begin action"), RoundClock->IsWaitingForRound());
		RoundClock->AdvanceForTest(GetDefault<USKKBGameRoundSettings>()->IntroDurationS);
		TestTrue(TEXT("a round of the flow counts down"), RoundClock->IsRunning());
	});

	Describe("ring cargo", [this]()
	{
		It("is drawn into the ship when the countdown ends", [this]()
		{
			if (!SpawnPlayWorld())
			{
				return;
			}
			ACargoRing* Ring = Ship->GetCargoRing();
			Ring->AddCargo(3);
			UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
			RoundClock->BeginRoundForTest(true, 0.f);
			TestFalse(TEXT("unlocked in play"), Ring->IsLocked());

			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 0.1f);
			TestTrue(TEXT("locked at the end"), Ring->IsLocked());
			Ring->StepRing(Ring->AbsorbDurationS + 0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
		});

		It("is drawn in by the flow's absorb action when the round has no countdown", [this]()
		{
			SpawnDirector(1);
			if (!SpawnPlayWorld())
			{
				return;
			}
			ACargoRing* Ring = Ship->GetCargoRing();
			Ring->AddCargo(3);
			GameState->GetGameRoundClock()->BeginRoundForTest(false, 0.f);
			FViewFlowActionContext Context;
			Context.Director = Director;
			Context.Subject = Ship;

			NewObject<USKKBAbsorbCargoAction>(Director)->Execute(Context);
			TestTrue(TEXT("locked"), Ring->IsLocked());
			Ring->StepRing(Ring->AbsorbDurationS + 0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
		});

		It("is gone and the ring unlocked after the round's reset", [this]()
		{
			if (!SpawnPlayWorld())
			{
				return;
			}
			ACargoRing* Ring = Ship->GetCargoRing();
			Ring->AddCargo(3);
			Ring->AbsorbAll();

			GameState->ResetRound();
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
			TestFalse(TEXT("unlocked"), Ring->IsLocked());
		});
	});

	It("flies the ship with the round's upgrades, and the round's reset takes them away", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		USKKBProgressionComponent* Progression = GameState->GetProgression();
		UShipUpgradeDefinition* Upgrades = NewObject<UShipUpgradeDefinition>(GameState);
		Progression->SetUpgrades(Upgrades);
		const FFlightControlParams Base = Ship->GetControlParams();
		const USphereComponent* PickupSphere = Cast<USphereComponent>(Ship->GetDefaultSubobjectByName(TEXT("PickupSphere")));
		if (!TestNotNull(TEXT("pickup sphere"), PickupSphere))
		{
			return;
		}

		Progression->RaiseLevel(EShipUpgrade::MaxSpeed);
		Progression->RaiseLevel(EShipUpgrade::Afterburner);
		Progression->RaiseLevel(EShipUpgrade::Turning);
		Progression->RaiseLevel(EShipUpgrade::PickupRange);
		Progression->RaiseLevel(EShipUpgrade::PickupRange);
		TestEqual(TEXT("TopSpeed"), Ship->GetControlParams().TopSpeed, Base.TopSpeed * Upgrades->TopSpeedScale[0]);
		const FFlightControlParams& Upgraded = Ship->GetControlParams();
		TestEqual(TEXT("boost cap, rounded up to whole m/s"), Upgraded.TopSpeed * Upgraded.AfterburnerMultiplier,
			FMath::CeilToFloat(Upgraded.TopSpeed * Base.AfterburnerMultiplier * Upgrades->AfterburnerScale[0] - 0.01f), 1e-3f);
		TestEqual(TEXT("TurnRate"), Ship->GetControlParams().TurnRate, Base.TurnRate * Upgrades->TurnRateScale[0]);
		TestEqual(TEXT("PitchRate"), Ship->GetControlParams().PitchRate, Base.PitchRate * Upgrades->TurnRateScale[0]);
		static_cast<AActor*>(Ship)->Tick(0.01f);
		TestEqual(TEXT("pickup radius at level 2"), PickupSphere->GetUnscaledSphereRadius(), Upgrades->PickupRadiusCm[1]);
		TestEqual(TEXT("cargo capacity at level 2"), Ship->GetCargoRing()->GetCapacity(), Upgrades->CargoCapacity[1]);

		GameState->ResetRound();
		TestEqual(TEXT("level after the reset"), Progression->GetLevel(EShipUpgrade::MaxSpeed), 0);
		TestEqual(TEXT("TopSpeed after the reset"), Ship->GetControlParams().TopSpeed, Base.TopSpeed);
		TestEqual(TEXT("TurnRate after the reset"), Ship->GetControlParams().TurnRate, Base.TurnRate);
		static_cast<AActor*>(Ship)->Tick(0.01f);
		TestEqual(TEXT("pickup radius after the reset"), PickupSphere->GetUnscaledSphereRadius(), Ship->GetCargoRing()->GetTuning().PickupRadiusCm);
		TestEqual(TEXT("cargo capacity after the reset"), Ship->GetCargoRing()->GetCapacity(), Ship->GetCargoRing()->GetTuning().Capacity);
	});

	It("ends the round's orders, cargo, score and slow motion, puts the ship back at its spawn and waits", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		RoundClock->BeginRoundForTest(true, 0.f);

		UCargoTypeDefinition* Cargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Cargo->SlotTag = DeliveryTags::CargoSlotSpecial;
		UOrderBoardComponent* Board = GameState->GetOrderBoard();
		const FOrderId Carried = Board->Add(Cargo, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
		Board->Add(Cargo, DeliveryTest::MakePlace(TEXT("PlanetC")), DeliveryTest::MakeShipArrival(TEXT("PlanetD")));
		TestTrue(TEXT("picked up"), Board->TryPickup(Carried, Ship));
		TestEqual(TEXT("held before the reset"), Ship->GetCargoHold()->GetItems().Num(), 1);

		USKKBScoreComponent* Score = Ship->GetScoreComponent();
		Score->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Score->SettleForDebug(ESKKBSettleKind::Auto);
		TestTrue(TEXT("scored before the reset"), Score->GetSnapshot().TotalScore > 0.0);

		USlowMotionPreset* Preset = NewObject<USlowMotionPreset>(GetTransientPackage());
		Preset->TimeScale = 0.25f;
		Preset->HoldS = 5.f;
		GameState->GetSlowMotion()->Play(Preset);
		GameState->GetSlowMotion()->Advance(0.1f);
		TestTrue(TEXT("slowed before the reset"), World->GetWorldSettings()->TimeDilation < 1.f);

		AActor* PlanetCarrier = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		PlanetCarrier->SetRootComponent(NewObject<USceneComponent>(PlanetCarrier));
		PlanetCarrier->GetRootComponent()->RegisterComponent();
		UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(PlanetCarrier);
		Receiver->RegisterComponent();
		Receiver->Configure(EPlanetColour::Red, 3, 100.f);
		TestTrue(TEXT("reserved"), Receiver->TryReserve());
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfied before the reset"), Receiver->Satisfaction, 1);

		Ship->SetActorLocation(FVector(-8000.0, 3000.0, 500.0));

		GameState->ResetRound();
		TestEqual(TEXT("receiver satisfaction back to zero"), Receiver->Satisfaction, 0);

		TestTrue(TEXT("waiting for the next round"), RoundClock->IsWaitingForRound());
		TestFalse(TEXT("out of play"), RoundClock->IsInPlay());
		TestEqual(TEXT("no orders"), Board->GetOrders().Num(), 0);
		TestEqual(TEXT("no cargo held"), Ship->GetCargoHold()->GetItems().Num(), 0);
		TestEqual(TEXT("no score"), Score->GetSnapshot().TotalScore, 0.0, 1e-9);
		TestFalse(TEXT("no slow motion"), GameState->GetSlowMotion()->IsPlaying());
		TestEqual(TEXT("time at full speed"), World->GetWorldSettings()->TimeDilation, 1.f);
		TestTrue(TEXT("ship at its spawn"), Ship->GetActorLocation().Equals(SpawnLocation, 1.0));
	});
}

#endif
