#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "Score/SeikanScoreComponent.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Score/Tests/SeikanScoreTestListener.h"
#include "Ship/SeikanShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanScoreCommandsSpec, "SeikanKyubin.Score.Commands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASeikanShipPawn* Ship = nullptr;

	USeikanScoreComponent* Score() const
	{
		return Ship ? Ship->GetScoreComponent() : nullptr;
	}

	/** Runs Command against the test world; false when the console manager does not know it. */
	bool Run(const TCHAR* Command, FStringOutputDevice& Out)
	{
		return IConsoleManager::Get().ProcessUserConsoleInput(Command, Out, World);
	}

	/** Runs a command whose output no test reads. */
	void RunQuietly(const TCHAR* Command)
	{
		IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World);
	}

	/** Binds every score delegate to a fresh listener owned by the ship. */
	USeikanScoreTestListener* Listen(USeikanScoreComponent* Component)
	{
		if (!Component || !Ship)
		{
			return nullptr;
		}
		USeikanScoreTestListener* Listener = NewObject<USeikanScoreTestListener>(Ship);
		Component->OnScoreEvent.AddDynamic(Listener, &USeikanScoreTestListener::OnScoreEvent);
		Component->OnScoreSettled.AddDynamic(Listener, &USeikanScoreTestListener::OnScoreSettled);
		Component->OnScoreReset.AddDynamic(Listener, &USeikanScoreTestListener::OnScoreReset);
		return Listener;
	}

END_DEFINE_SPEC(FSeikanScoreCommandsSpec)

void FSeikanScoreCommandsSpec::Define()
{
	BeforeEach([this]()
	{
		World = SeikanScoreTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		SeikanScoreTest::InitializeActorsForPlay(World);
		Ship = SeikanScoreTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->DispatchBeginPlay();
		if (USeikanScoreComponent* Component = Score())
		{
			Component->SetTuningForTest(SeikanScoreTest::MakeTestTuning(Ship));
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
	});

	It("changes the snapshot from seikan.ScoreEvent", [this]()
	{
		USeikanScoreComponent* Component = Score();
		USeikanScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		FStringOutputDevice DeliveryOutput;
		TestTrue(TEXT("the delivery command ran"), Run(TEXT("seikan.ScoreEvent delivery"), DeliveryOutput));
		const FSeikanScoreSnapshot AfterDelivery = Component->GetSnapshot();
		TestEqual(TEXT("one event"), AfterDelivery.EventCount, 1);
		TestEqual(TEXT("the delivery base"), AfterDelivery.Pool, 400.0, 1e-6);
		TestEqual(TEXT("the delivery's mult step"), AfterDelivery.Mult, 1.5f, 1e-4f);
		TestEqual(TEXT("the first chain"), AfterDelivery.ChainCount, 1);
		TestTrue(TEXT("the delivery opens the combo"), AfterDelivery.bComboActive);

		FStringOutputDevice NearMissOutput;
		TestTrue(TEXT("the near-miss command ran"), Run(TEXT("seikan.ScoreEvent nearMiss"), NearMissOutput));
		const FSeikanScoreSnapshot AfterNearMiss = Component->GetSnapshot();
		TestEqual(TEXT("two events"), AfterNearMiss.EventCount, 2);
		TestEqual(TEXT("the near-miss base"), AfterNearMiss.Pool, 600.0, 1e-6);
		TestEqual(TEXT("the near-miss's mult step"), AfterNearMiss.Mult, 1.75f, 1e-4f);

		FStringOutputDevice SharpTurnOutput;
		TestTrue(TEXT("the sharp-turn command ran"), Run(TEXT("seikan.ScoreEvent sharpTurn"), SharpTurnOutput));
		FStringOutputDevice DriftOutput;
		TestTrue(TEXT("the drift command ran"), Run(TEXT("seikan.ScoreEvent drift"), DriftOutput));
		const FSeikanScoreSnapshot AfterAll = Component->GetSnapshot();
		TestEqual(TEXT("four events"), AfterAll.EventCount, 4);
		TestEqual(TEXT("the debug events' bases"), Listener->EventBases.Num(), 4);
		if (Listener->EventBases.Num() == 4)
		{
			TestEqual(TEXT("the delivery base is its parameter"), Listener->EventBases[0], 400.f, 1e-4f);
			TestEqual(TEXT("the near-miss base is its parameter"), Listener->EventBases[1], 200.f, 1e-4f);
			TestEqual(TEXT("the sharp-turn base is its parameter"), Listener->EventBases[2], 100.f, 1e-4f);
			TestEqual(TEXT("the drift base is its parameter"), Listener->EventBases[3], 50.f, 1e-4f);
		}
	});

	It("gives the second delivery chain 2", [this]()
	{
		USeikanScoreComponent* Component = Score();
		USeikanScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		const FSeikanScoreSnapshot Snapshot = Component->GetSnapshot();
		TestEqual(TEXT("two deliveries"), Snapshot.EventCount, 2);
		TestEqual(TEXT("the chain is 2"), Snapshot.ChainCount, 2);
		TestEqual(TEXT("400 then 800 in the pool"), Snapshot.Pool, 1200.0, 1e-6);
		TestEqual(TEXT("two mult steps"), Snapshot.Mult, 2.f, 1e-4f);
		if (TestEqual(TEXT("two recorded events"), Listener->EventBases.Num(), 2))
		{
			TestEqual(TEXT("the first delivery is 400"), Listener->EventBases[0], 400.f, 1e-4f);
			TestEqual(TEXT("the second delivery is 800"), Listener->EventBases[1], 800.f, 1e-4f);
			TestEqual(TEXT("the first chain"), Listener->EventChains[0], 1);
			TestEqual(TEXT("the second chain"), Listener->EventChains[1], 2);
		}
	});

	It("closes the combo from seikan.ScoreSettle and pays it out", [this]()
	{
		USeikanScoreComponent* Component = Score();
		USeikanScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		FStringOutputDevice AutoOutput;
		TestTrue(TEXT("the auto settle ran"), Run(TEXT("seikan.ScoreSettle auto"), AutoOutput));
		const FSeikanScoreSnapshot AfterAuto = Component->GetSnapshot();
		TestFalse(TEXT("the combo is closed"), AfterAuto.bComboActive);
		TestEqual(TEXT("1200 x 2.0 was paid out"), AfterAuto.TotalScore, 2400.0, 1e-6);
		TestEqual(TEXT("the pool is empty"), AfterAuto.Pool, 0.0, 1e-6);
		TestEqual(TEXT("the mult is back to 1"), AfterAuto.Mult, 1.f, 1e-4f);
		TestEqual(TEXT("the chain is back to 0"), AfterAuto.ChainCount, 0);
		TestEqual(TEXT("one settle"), AfterAuto.SettleCount, 1);
		TestEqual(TEXT("the recorded settle kind"), Listener->CountSettles(ESeikanSettleKind::Auto), 1);
		TestEqual(TEXT("the recorded payout"), Listener->SettleScores.Num() == 1 ? Listener->SettleScores[0] : -1.0,
			2400.0, 1e-6);

		// matchEnd and interrupt are the same command with another kind.
		RunQuietly(TEXT("seikan.ScoreEvent nearMiss"));
		FStringOutputDevice MatchEndOutput;
		TestTrue(TEXT("the match-end settle ran"), Run(TEXT("seikan.ScoreSettle matchEnd"), MatchEndOutput));
		TestEqual(TEXT("the recorded match end"), Listener->CountSettles(ESeikanSettleKind::MatchEnd), 1);
		RunQuietly(TEXT("seikan.ScoreEvent nearMiss"));
		FStringOutputDevice InterruptOutput;
		TestTrue(TEXT("the interrupt settle ran"), Run(TEXT("seikan.ScoreSettle interrupt"), InterruptOutput));
		TestEqual(TEXT("the recorded interrupt"), Listener->CountSettles(ESeikanSettleKind::Interrupt), 1);

		// A closed combo does not settle again.
		const int32 SettlesBefore = Component->GetSnapshot().SettleCount;
		RunQuietly(TEXT("seikan.ScoreSettle auto"));
		TestEqual(TEXT("no settle on a closed combo"), Component->GetSnapshot().SettleCount, SettlesBefore);
	});

	It("zeroes the score from seikan.ScoreReset and keeps the ship where it is", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}

		// Put the ship somewhere other than the spawn pose; the listener is made after it, so only the command's
		// reset is recorded.
		Ship->ResetTo(FTransform(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 2000.0, 3000.0)));
		USeikanScoreTestListener* Listener = Listen(Component);
		if (!TestNotNull(TEXT("listener"), Listener))
		{
			return;
		}

		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		FStringOutputDevice ResetOutput;
		TestTrue(TEXT("the reset command ran"), Run(TEXT("seikan.ScoreReset"), ResetOutput));
		const FSeikanScoreSnapshot Snapshot = Component->GetSnapshot();
		TestEqual(TEXT("the total is zero"), Snapshot.TotalScore, 0.0, 1e-9);
		TestEqual(TEXT("the pool is zero"), Snapshot.Pool, 0.0, 1e-9);
		TestEqual(TEXT("the energy is zero"), Snapshot.Energy, 0.f, 1e-6f);
		TestEqual(TEXT("the mult is 1"), Snapshot.Mult, 1.f, 1e-4f);
		TestEqual(TEXT("the chain is 0"), Snapshot.ChainCount, 0);
		TestEqual(TEXT("the events are cleared"), Snapshot.EventCount, 0);
		TestFalse(TEXT("the combo is closed"), Snapshot.bComboActive);
		TestEqual(TEXT("one OnScoreReset"), Listener->ResetCount, 1);
		TestTrue(TEXT("the ship stays where it was"), Ship->GetActorLocation().Equals(FVector(1000.0, 2000.0, 3000.0), 1e-3));
		TestTrue(TEXT("the ship keeps its rotation"), Ship->GetActorRotation().Equals(FRotator(0.0, 45.0, 0.0), 1e-3));

		// The reset cleared the chain too, so the next delivery starts it again at 1.
		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		TestEqual(TEXT("the chain starts again"), Component->GetSnapshot().ChainCount, 1);
	});

	It("prints usage for a bad name and changes nothing", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		RunQuietly(TEXT("seikan.ScoreEvent delivery"));
		const FSeikanScoreSnapshot Before = Component->GetSnapshot();

		FStringOutputDevice EventOutput;
		TestTrue(TEXT("the bad event command ran"), Run(TEXT("seikan.ScoreEvent nope"), EventOutput));
		TestTrue(*FString::Printf(TEXT("names the event usage: %s"), *EventOutput),
			EventOutput.Contains(TEXT("Usage: seikan.ScoreEvent nearMiss|sharpTurn|drift|delivery")));

		FStringOutputDevice SettleOutput;
		TestTrue(TEXT("the bad settle command ran"), Run(TEXT("seikan.ScoreSettle nope"), SettleOutput));
		TestTrue(*FString::Printf(TEXT("names the settle usage: %s"), *SettleOutput),
			SettleOutput.Contains(TEXT("Usage: seikan.ScoreSettle auto|interrupt|matchEnd")));

		FStringOutputDevice MissingEventOutput;
		Run(TEXT("seikan.ScoreEvent"), MissingEventOutput);
		TestTrue(TEXT("no argument is the same usage"), MissingEventOutput.Contains(TEXT("Usage: seikan.ScoreEvent")));

		FStringOutputDevice MissingSettleOutput;
		Run(TEXT("seikan.ScoreSettle"), MissingSettleOutput);
		TestTrue(TEXT("no argument is the settle usage"), MissingSettleOutput.Contains(TEXT("Usage: seikan.ScoreSettle")));

		FStringOutputDevice ResetOutput;
		TestTrue(TEXT("the reset usage ran"), Run(TEXT("seikan.ScoreReset extra"), ResetOutput));
		TestTrue(TEXT("the reset takes no argument"), ResetOutput.Contains(TEXT("Usage: seikan.ScoreReset")));

		const FSeikanScoreSnapshot After = Component->GetSnapshot();
		TestEqual(TEXT("the bad names did not event"), After.EventCount, Before.EventCount);
		TestEqual(TEXT("the bad names did not settle"), After.SettleCount, Before.SettleCount);
		TestEqual(TEXT("the pool is unchanged"), After.Pool, Before.Pool, 1e-9);
		TestEqual(TEXT("the mult is unchanged"), After.Mult, Before.Mult, 1e-6f);
		TestEqual(TEXT("the chain is unchanged"), After.ChainCount, Before.ChainCount);
	});

	It("refuses outside a game world", [this]()
	{
		// A placed ship in the editor world owns its state; the commands are play-mode tools only.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		for (const TCHAR* Command : { TEXT("seikan.ScoreEvent nearMiss"), TEXT("seikan.ScoreSettle auto"),
			TEXT("seikan.ScoreReset") })
		{
			FStringOutputDevice Output;
			TestTrue(*FString::Printf(TEXT("the command ran: %s"), Command),
				IConsoleManager::Get().ProcessUserConsoleInput(Command, Output, EditorWorld));
			TestTrue(*FString::Printf(TEXT("refuses %s: %s"), Command, *Output),
				Output.Contains(TEXT("PIE or a game world only")));
		}
		EditorWorld->DestroyWorld(false);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
