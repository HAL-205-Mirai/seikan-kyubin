#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cargo/CargoRing.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "Record/SKKBRecordRoundHook.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

BEGIN_DEFINE_SPEC(FSKKBRecordRoundHookSpec, "SKKB.Record.RoundHook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* RecordWorld = nullptr;
	ASKKBGameState* RecordGameState = nullptr;
	ASKKBShipPawn* RecordShip = nullptr;
	AViewFlowDirector* RecordDirector = nullptr;
	USKKBRecordRoundHook* RecordHook = nullptr;
	IConsoleVariable* RecordBootToStart = nullptr;
	int32 RecordBootToStartBefore = 0;
	const FVector RecordSpawnLocation = FVector(5000.0, 0.0, 0.0);

	int32 RecordClearCalls = 0;
	int32 RecordBeginPendingCalls = 0;
	int32 RecordSubmitCalls = 0;
	int32 RecordSubmitScoreValue = 0;
	int32 RecordSubmitMaxComboValue = 0;
	int32 RecordSubmitDurationS = 0;

	/** A director with a Flow asset, not begun; viewflow.BootToStart decides whether it will run. */
	void RecordSpawnDirector(int32 RecordBootToStartValue)
	{
		RecordBootToStart->Set(RecordBootToStartValue, ECVF_SetByCode);
		RecordDirector = RecordWorld->SpawnActor<AViewFlowDirector>(AViewFlowDirector::StaticClass(), FTransform::Identity);
		RecordDirector->Flow = NewObject<UViewFlowAsset>(RecordDirector);
		FViewFlowView& RecordGameplay = RecordDirector->Flow->Views.AddDefaulted_GetRef();
		RecordGameplay.Id = TEXT("gameplay");
		RecordGameplay.NextView = TEXT("ending");
		RecordDirector->Flow->Views.AddDefaulted_GetRef().Id = TEXT("ending");
	}

	/** The game state and player 0's ship, both begun, the ship spawned at RecordSpawnLocation. */
	bool RecordSpawnPlayWorld()
	{
		RecordGameState = RecordWorld->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		RecordShip = RecordWorld->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(RecordSpawnLocation));
		if (!TestNotNull(TEXT("game state"), RecordGameState) || !TestNotNull(TEXT("ship"), RecordShip))
		{
			return false;
		}
		RecordWorld->SetGameState(RecordGameState);
		RecordShip->CargoRingClass = ACargoRing::StaticClass();
		RecordWorld->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity)->Possess(RecordShip);
		// The bare world has no cargo ring tuning asset; the ring uses the class defaults and logs once.
		AddExpectedErrorPlain(TEXT("has no Tuning; the cargo ring uses the class defaults"),
			EAutomationExpectedErrorFlags::Contains, 1);
		RecordShip->DispatchBeginPlay();
		RecordGameState->DispatchBeginPlay();
		return true;
	}

	UGameRoundClockComponent* RecordRoundClock() const
	{
		return RecordGameState ? RecordGameState->GetGameRoundClock() : nullptr;
	}

	/** Drives the real round clock to its end, which broadcasts OnRoundEnded. */
	void RecordRunRoundToEnd()
	{
		if (UGameRoundClockComponent* RecordClock = RecordRoundClock())
		{
			RecordClock->AdvanceForTest(RecordClock->GetRoundDurationS() + 1.f);
		}
	}

END_DEFINE_SPEC(FSKKBRecordRoundHookSpec)

void FSKKBRecordRoundHookSpec::Define()
{
	BeforeEach([this]()
	{
		RecordBootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		TestNotNull(TEXT("viewflow.BootToStart"), RecordBootToStart);
		RecordBootToStartBefore = RecordBootToStart ? RecordBootToStart->GetInt() : 0;
		RecordClearCalls = 0;
		RecordBeginPendingCalls = 0;
		RecordSubmitCalls = 0;
		RecordSubmitScoreValue = 0;
		RecordSubmitMaxComboValue = 0;
		RecordWorld = UWorld::CreateWorld(EWorldType::Game, false);
		if (TestNotNull(TEXT("world"), RecordWorld))
		{
			RecordWorld->InitializeActorsForPlay(FURL());
			RecordHook = RecordWorld->GetSubsystem<USKKBRecordRoundHook>();
			if (TestNotNull(TEXT("round hook"), RecordHook))
			{
				FSKKBRecordRoundSink RecordSink;
				RecordSink.Clear = [this]() { ++RecordClearCalls; };
				RecordSink.BeginPending = [this]() { ++RecordBeginPendingCalls; };
				RecordSink.Submit = [this](int32 RecordScore, int32 RecordMaxCombo, int32 DurationS)
				{
					++RecordSubmitCalls;
					RecordSubmitScoreValue = RecordScore;
					RecordSubmitMaxComboValue = RecordMaxCombo;
					RecordSubmitDurationS = DurationS;
				};
				RecordHook->SetSinkForTest(MoveTemp(RecordSink));
			}
		}
	});

	AfterEach([this]()
	{
		if (RecordBootToStart)
		{
			RecordBootToStart->Set(RecordBootToStartBefore, ECVF_SetByCode);
		}
		if (RecordWorld)
		{
			if (AWorldSettings* RecordWorldSettings = RecordWorld->GetWorldSettings())
			{
				RecordWorldSettings->SetTimeDilation(1.f);
			}
			RecordWorld->DestroyWorld(false);
		}
		RecordWorld = nullptr;
		RecordGameState = nullptr;
		RecordShip = nullptr;
		RecordDirector = nullptr;
		RecordHook = nullptr;
	});

	It("submits the round's score and best combo on the tick after it ends", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordGameState->ResetRound();
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);

		USKKBScoreComponent* RecordScore = RecordShip->GetScoreComponent();
		if (!TestNotNull(TEXT("score component"), RecordScore))
		{
			return;
		}
		RecordScore->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		TestEqual(TEXT("an unsettled combo has no best yet"), RecordScore->GetSnapshot().BestComboScore, 0.0, 1e-9);
		RecordScore->SettleForDebug(ESKKBSettleKind::Auto);
		TestEqual(TEXT("the first payout becomes the best"), RecordScore->GetSnapshot().BestComboScore, 250.0, 1e-9);

		// The end settles a second, smaller payout: the total and the best differ, so a swapped pair fails below.
		RecordScore->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
		RecordRunRoundToEnd();
		TestEqual(TEXT("the end event begins the pending record"), RecordBeginPendingCalls, 1);
		TestEqual(TEXT("nothing is submitted during the event"), RecordSubmitCalls, 0);

		RecordHook->Tick(0.1f);
		const FSKKBScoreSnapshot RecordSnapshot = RecordScore->GetSnapshot();
		TestEqual(TEXT("one submit"), RecordSubmitCalls, 1);
		TestEqual(TEXT("the score is the floored total"), RecordSubmitScoreValue,
			FMath::FloorToInt32(static_cast<float>(RecordSnapshot.TotalScore)));
		TestEqual(TEXT("the max combo is the floored best combo"), RecordSubmitMaxComboValue,
			FMath::FloorToInt32(static_cast<float>(RecordSnapshot.BestComboScore)));
		TestTrue(TEXT("the end settle gave the best combo a payout"), RecordSubmitMaxComboValue > 0);
		TestTrue(TEXT("the total differs from the best"), RecordSubmitScoreValue != RecordSubmitMaxComboValue);
		TestEqual(TEXT("the total is the sum of both payouts"), RecordSubmitScoreValue, 375);
		TestEqual(TEXT("the best is the first payout"), RecordSubmitMaxComboValue, 250);

		RecordHook->Tick(0.1f);
		TestEqual(TEXT("a play is submitted once"), RecordSubmitCalls, 1);
	});

	It("does not submit when the flow moved to another view before the end", [this]()
	{
		RecordSpawnDirector(1);
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordDirector->Snap(TEXT("gameplay"));
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		RecordDirector->Snap(TEXT("ending"));
		RecordHook->Tick(0.1f);

		// A view that is not the round view and not a transition is config or flow-asset drift: warn.
		AddExpectedErrorPlain(TEXT("Round end: the flow showed view 'ending'"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordRunRoundToEnd();
		TestEqual(TEXT("the skip is a warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Round end: the flow showed view")), 1);
		TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Round end: the flow showed view")), 0);
		TestEqual(TEXT("no pending record"), RecordBeginPendingCalls, 0);
		TestEqual(TEXT("no submit"), RecordSubmitCalls, 0);
	});

	It("submits when the flow stayed in the round view through the end", [this]()
	{
		RecordSpawnDirector(1);
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordDirector->Snap(TEXT("gameplay"));
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);

		RecordRunRoundToEnd();
		TestEqual(TEXT("pending"), RecordBeginPendingCalls, 1);
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("one submit"), RecordSubmitCalls, 1);
	});

	It("submits once for each round duration including consecutive changes", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		IConsoleVariable* RecordDuration = IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Round.DurationS"));
		if (!TestNotNull(TEXT("skkb.Round.DurationS"), RecordDuration))
		{
			return;
		}
		const float RecordDurationBefore = RecordDuration->GetFloat();
		int32 ExpectedPlays = 0;
		for (const float RecordLengthS : { 300.f, 60.f, 180.f })
		{
			RecordGameState->ResetRound();
			RecordDuration->Set(RecordLengthS, ECVF_SetByCode);
			RecordRoundClock()->BeginRoundForTest(true, 0.f);
			RecordHook->Tick(0.1f);
			TestEqual(TEXT("applied duration"), RecordRoundClock()->GetRoundDurationS(), RecordLengthS);
			RecordRunRoundToEnd();
			++ExpectedPlays;
			TestEqual(TEXT("pending record"), RecordBeginPendingCalls, ExpectedPlays);
			RecordHook->Tick(0.1f);
			RecordHook->Tick(0.1f);
			TestEqual(TEXT("one submission per play"), RecordSubmitCalls, ExpectedPlays);
			TestEqual(TEXT("submitted clock duration"), RecordSubmitDurationS, static_cast<int32>(RecordLengthS));
		}
		RecordDuration->Set(RecordDurationBefore, ECVF_SetByCode);
	});

	It("does not submit when the flow was transitioning away at the last tick", [this]()
	{
		RecordSpawnDirector(1);
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordDirector->Snap(TEXT("gameplay"));
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		RecordDirector->Next();
		TestTrue(TEXT("transitioning"), RecordDirector->IsTransitioning());
		TestTrue(TEXT("still showing the round view"), RecordDirector->GetCurrentView() == TEXT("gameplay"));
		RecordHook->Tick(0.1f);

		// A transition detected at the last tick is the debug-skip path and keeps its Log level. Log lines do not
		// reach GWarn, so the capture can only prove that this skip did not warn.
		FSKKBRecordLogCapture RecordCapture;
		RecordRunRoundToEnd();
		TestEqual(TEXT("the transition skip is not a warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Round end: the flow showed view")), 0);
		TestEqual(TEXT("not an error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Round end: the flow showed view")), 0);
		TestEqual(TEXT("no pending record"), RecordBeginPendingCalls, 0);
		TestEqual(TEXT("no submit"), RecordSubmitCalls, 0);
	});

	It("uses the last tick's view sample whatever runs first in the broadcast", [this]()
	{
		RecordSpawnDirector(1);
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordDirector->Snap(TEXT("gameplay"));
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		// Added after the hook's subscription, so it runs before the hook: the flow leaves the round view in the
		// broadcast itself. The sampled view must still decide.
		RecordRoundClock()->OnRoundEnded.AddLambda([this]() { RecordDirector->Next(); });

		RecordRunRoundToEnd();
		TestEqual(TEXT("the sampled view decides"), RecordBeginPendingCalls, 1);
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("one submit"), RecordSubmitCalls, 1);
	});

	It("clears the last play when a new round starts", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordGameState->ResetRound();
		TestFalse(TEXT("out of play while waiting"), RecordRoundClock()->IsInPlay());
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("nothing to clear while waiting"), RecordClearCalls, 0);

		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		TestTrue(TEXT("in play"), RecordRoundClock()->IsInPlay());
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("cleared once for the new round"), RecordClearCalls, 1);
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("not cleared again in the same round"), RecordClearCalls, 1);
		TestEqual(TEXT("no round ended"), RecordSubmitCalls, 0);
	});

	It("clears instead of submitting when the ship is gone", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		RecordRunRoundToEnd();
		// The spec's bare world has no world context, which DestroyActor warns about once per destroyed actor.
		AddExpectedErrorPlain(TEXT("World has no context"), EAutomationExpectedErrorFlags::Contains, 4);
		RecordShip->Destroy();
		RecordShip = nullptr;

		AddExpectedErrorPlain(TEXT("no player ship or score component"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("cleared"), RecordClearCalls, 1);
		TestEqual(TEXT("no submit"), RecordSubmitCalls, 0);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("no player ship or score component")), 1);
		TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("no player ship or score component")), 0);
	});

	It("clears instead of submitting when the next round has already started", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		RecordRunRoundToEnd();

		RecordGameState->ResetRound();
		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordHook->Tick(0.1f);
		TestEqual(TEXT("no submit"), RecordSubmitCalls, 0);
		TestTrue(TEXT("cleared at least once"), RecordClearCalls >= 1);
	});

	It("is ticked by its world, which subscribes it", [this]()
	{
		if (!RecordSpawnPlayWorld())
		{
			return;
		}
		RecordGameState->ResetRound();
		// A bare test world is not in the engine's world list, and UWorld::Tick asserts on its first world-context
		// lookup. A temporary context lets the world's own tick run; it is removed before the round starts.
		FWorldContext& RecordContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		RecordContext.SetCurrentWorld(RecordWorld);
		RecordWorld->Tick(LEVELTICK_All, 0.01f);
		GEngine->DestroyWorldContext(RecordWorld);

		RecordRoundClock()->BeginRoundForTest(true, 0.f);
		RecordRunRoundToEnd();
		TestEqual(TEXT("the world's tick subscribed the hook"), RecordBeginPendingCalls, 1);
	});
}

#endif
