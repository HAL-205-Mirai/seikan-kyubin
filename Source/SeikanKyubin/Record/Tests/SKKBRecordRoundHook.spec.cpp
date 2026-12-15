#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cargo/CargoRing.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameRound/GameRoundClockComponent.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "HAL/IConsoleManager.h"
#include "Record/SKKBRecordRoundHook.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

BEGIN_DEFINE_SPEC(FSKKBRecordRoundHookSpec, "SKKB.Record.RoundHook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	AViewFlowDirector* Director = nullptr;
	USKKBRecordRoundHook* Hook = nullptr;
	IConsoleVariable* BootToStart = nullptr;
	int32 BootToStartBefore = 0;
	const FVector SpawnLocation = FVector(5000.0, 0.0, 0.0);

	int32 ClearCalls = 0;
	int32 BeginPendingCalls = 0;
	int32 SubmitCalls = 0;
	int32 SubmitScoreValue = 0;
	int32 SubmitMaxComboValue = 0;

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
		// The bare world has no cargo ring tuning asset; the ring uses the class defaults and logs once.
		AddExpectedErrorPlain(TEXT("has no Tuning; the cargo ring uses the class defaults"),
			EAutomationExpectedErrorFlags::Contains, 1);
		Ship->DispatchBeginPlay();
		GameState->DispatchBeginPlay();
		return true;
	}

	UGameRoundClockComponent* RoundClock() const
	{
		return GameState ? GameState->GetGameRoundClock() : nullptr;
	}

	/** Drives the real round clock to its end, which broadcasts OnRoundEnded. */
	void RunRoundToEnd()
	{
		if (UGameRoundClockComponent* RecordClock = RoundClock())
		{
			RecordClock->AdvanceForTest(GetDefault<USKKBGameRoundSettings>()->RoundDurationS + 1.f);
		}
	}

END_DEFINE_SPEC(FSKKBRecordRoundHookSpec)

void FSKKBRecordRoundHookSpec::Define()
{
	BeforeEach([this]()
	{
		BootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		TestNotNull(TEXT("viewflow.BootToStart"), BootToStart);
		BootToStartBefore = BootToStart ? BootToStart->GetInt() : 0;
		ClearCalls = 0;
		BeginPendingCalls = 0;
		SubmitCalls = 0;
		SubmitScoreValue = 0;
		SubmitMaxComboValue = 0;
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (TestNotNull(TEXT("world"), World))
		{
			World->InitializeActorsForPlay(FURL());
			Hook = World->GetSubsystem<USKKBRecordRoundHook>();
			if (TestNotNull(TEXT("round hook"), Hook))
			{
				FSKKBRecordRoundSink RecordSink;
				RecordSink.Clear = [this]() { ++ClearCalls; };
				RecordSink.BeginPending = [this]() { ++BeginPendingCalls; };
				RecordSink.Submit = [this](int32 RecordScore, int32 RecordMaxCombo)
				{
					++SubmitCalls;
					SubmitScoreValue = RecordScore;
					SubmitMaxComboValue = RecordMaxCombo;
				};
				Hook->SetSinkForTest(MoveTemp(RecordSink));
			}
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
			if (AWorldSettings* RecordWorldSettings = World->GetWorldSettings())
			{
				RecordWorldSettings->SetTimeDilation(1.f);
			}
			World->DestroyWorld(false);
		}
		World = nullptr;
		GameState = nullptr;
		Ship = nullptr;
		Director = nullptr;
		Hook = nullptr;
	});

	It("submits the round's score and best combo on the tick after it ends", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		GameState->ResetRound();
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);

		USKKBScoreComponent* RecordScore = Ship->GetScoreComponent();
		if (!TestNotNull(TEXT("score component"), RecordScore))
		{
			return;
		}
		RecordScore->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		TestEqual(TEXT("an unsettled combo has no best yet"), RecordScore->GetSnapshot().BestComboScore, 0.0, 1e-9);

		RunRoundToEnd();
		TestEqual(TEXT("the end event begins the pending record"), BeginPendingCalls, 1);
		TestEqual(TEXT("nothing is submitted during the event"), SubmitCalls, 0);

		Hook->Tick(0.1f);
		const FSKKBScoreSnapshot RecordSnapshot = RecordScore->GetSnapshot();
		TestEqual(TEXT("one submit"), SubmitCalls, 1);
		TestEqual(TEXT("the score is the floored total"), SubmitScoreValue,
			FMath::FloorToInt32(static_cast<float>(RecordSnapshot.TotalScore)));
		TestEqual(TEXT("the max combo is the floored best combo"), SubmitMaxComboValue,
			FMath::FloorToInt32(static_cast<float>(RecordSnapshot.BestComboScore)));
		TestTrue(TEXT("the end settle gave the best combo a payout"), SubmitMaxComboValue > 0);

		Hook->Tick(0.1f);
		TestEqual(TEXT("a play is submitted once"), SubmitCalls, 1);
	});

	It("does not submit when the flow moved to another view before the end", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		Director->Snap(TEXT("ending"));
		Hook->Tick(0.1f);

		RunRoundToEnd();
		TestEqual(TEXT("no pending record"), BeginPendingCalls, 0);
		TestEqual(TEXT("no submit"), SubmitCalls, 0);
	});

	It("submits when the flow stayed in the round view through the end", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);

		RunRoundToEnd();
		TestEqual(TEXT("pending"), BeginPendingCalls, 1);
		Hook->Tick(0.1f);
		TestEqual(TEXT("one submit"), SubmitCalls, 1);
	});

	It("does not submit when the flow was transitioning away at the last tick", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		Director->Next();
		TestTrue(TEXT("transitioning"), Director->IsTransitioning());
		TestTrue(TEXT("still showing the round view"), Director->GetCurrentView() == TEXT("gameplay"));
		Hook->Tick(0.1f);

		RunRoundToEnd();
		TestEqual(TEXT("no pending record"), BeginPendingCalls, 0);
		TestEqual(TEXT("no submit"), SubmitCalls, 0);
	});

	It("uses the last tick's view sample whatever runs first in the broadcast", [this]()
	{
		SpawnDirector(1);
		if (!SpawnPlayWorld())
		{
			return;
		}
		Director->Snap(TEXT("gameplay"));
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		// Added after the hook's subscription, so it runs before the hook: the flow leaves the round view in the
		// broadcast itself. The sampled view must still decide.
		RoundClock()->OnRoundEnded.AddLambda([this]() { Director->Next(); });

		RunRoundToEnd();
		TestEqual(TEXT("the sampled view decides"), BeginPendingCalls, 1);
		Hook->Tick(0.1f);
		TestEqual(TEXT("one submit"), SubmitCalls, 1);
	});

	It("clears the last play when a new round starts", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		GameState->ResetRound();
		TestFalse(TEXT("out of play while waiting"), RoundClock()->IsInPlay());
		Hook->Tick(0.1f);
		TestEqual(TEXT("nothing to clear while waiting"), ClearCalls, 0);

		RoundClock()->BeginRoundForTest(true, 0.f);
		TestTrue(TEXT("in play"), RoundClock()->IsInPlay());
		Hook->Tick(0.1f);
		TestEqual(TEXT("cleared once for the new round"), ClearCalls, 1);
		Hook->Tick(0.1f);
		TestEqual(TEXT("not cleared again in the same round"), ClearCalls, 1);
		TestEqual(TEXT("no round ended"), SubmitCalls, 0);
	});

	It("clears instead of submitting when the ship is gone", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		RunRoundToEnd();
		// The spec's bare world has no world context, which DestroyActor warns about once per destroyed actor.
		AddExpectedErrorPlain(TEXT("World has no context"), EAutomationExpectedErrorFlags::Contains, 4);
		Ship->Destroy();
		Ship = nullptr;

		AddExpectedErrorPlain(TEXT("no player ship or score component"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		Hook->Tick(0.1f);
		TestEqual(TEXT("cleared"), ClearCalls, 1);
		TestEqual(TEXT("no submit"), SubmitCalls, 0);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("no player ship or score component")), 1);
		TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("no player ship or score component")), 0);
	});

	It("clears instead of submitting when the next round has already started", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		RunRoundToEnd();

		GameState->ResetRound();
		RoundClock()->BeginRoundForTest(true, 0.f);
		Hook->Tick(0.1f);
		TestEqual(TEXT("no submit"), SubmitCalls, 0);
		TestTrue(TEXT("cleared at least once"), ClearCalls >= 1);
	});

	It("is ticked by its world, which subscribes it", [this]()
	{
		if (!SpawnPlayWorld())
		{
			return;
		}
		GameState->ResetRound();
		// A bare test world is not in the engine's world list, and UWorld::Tick asserts on its first world-context
		// lookup. A temporary context lets the world's own tick run; it is removed before the round starts.
		FWorldContext& RecordContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		RecordContext.SetCurrentWorld(World);
		World->Tick(LEVELTICK_All, 0.01f);
		GEngine->DestroyWorldContext(World);

		RoundClock()->BeginRoundForTest(true, 0.f);
		RunRoundToEnd();
		TestEqual(TEXT("the world's tick subscribed the hook"), BeginPendingCalls, 1);
	});
}

#endif
