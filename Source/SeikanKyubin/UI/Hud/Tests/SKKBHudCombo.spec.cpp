#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Hud/SKKBHudComboFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudComboSpec, "SKKB.Hud.Combo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;

	USKKBScoreComponent* Score() const
	{
		return Ship ? Ship->GetScoreComponent() : nullptr;
	}

	/** One HUD tick's drain, as the HUD reads it. */
	FSKKBHudComboFrame Gather()
	{
		USKKBScoreComponent* Component = Score();
		return Component ? FSKKBHudComboFrame::FromDrain(Component->TakeNotices()) : FSKKBHudComboFrame();
	}

END_DEFINE_SPEC(FSKKBHudComboSpec)

void FSKKBHudComboSpec::Define()
{
	Describe("the timer", [this]()
	{
		It("is the share of the window left", [this]()
		{
			TestEqual(TEXT("half"), SKKBHudCombo::TimerRatio(1.5f, 3.f), 0.5f);
			TestEqual(TEXT("full"), SKKBHudCombo::TimerRatio(3.f, 3.f), 1.f);
			TestEqual(TEXT("empty"), SKKBHudCombo::TimerRatio(0.f, 3.f), 0.f);
		});

		It("clamps to 0 and 1", [this]()
		{
			TestEqual(TEXT("over the window"), SKKBHudCombo::TimerRatio(4.f, 3.f), 1.f);
			TestEqual(TEXT("under zero"), SKKBHudCombo::TimerRatio(-1.f, 3.f), 0.f);
		});

		It("is 0 without a window", [this]()
		{
			TestEqual(TEXT("zero window"), SKKBHudCombo::TimerRatio(1.f, 0.f), 0.f);
		});
	});

	Describe("the ghost landing", [this]()
	{
		const auto ExpectOffset = [this](const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected)
		{
			TestTrue(*FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1.e-3));
		};

		It("moves the ink's right edge onto the target at scale 1", [ExpectOffset]()
		{
			ExpectOffset(TEXT("target delta minus half the ink width"), SKKBHudCombo::GhostLandingOffset(FVector2D(500.0, 400.0), FVector2D(100.0, 50.0), 1.f, 80.f), FVector2D(-440.0, -350.0));
		});

		It("divides the absolute delta by the layout scale", [ExpectOffset]()
		{
			ExpectOffset(TEXT("delta over 0.6667 minus half the ink width"), SKKBHudCombo::GhostLandingOffset(FVector2D(600.0, 300.0), FVector2D(0.0, 0.0), 2.f / 3.f, 90.f), FVector2D(-945.0, -450.0));
		});

		It("is zero without a layout scale", [ExpectOffset]()
		{
			ExpectOffset(TEXT("scale 0"), SKKBHudCombo::GhostLandingOffset(FVector2D(500.0, 400.0), FVector2D(100.0, 50.0), 0.f, 80.f), FVector2D::ZeroVector);
		});
	});

	Describe("the timer bar", [this]()
	{
		constexpr float Tick = 1.f / 60.f;
		constexpr float TrueRise = 0.1f;
		constexpr float DelayedRise = 0.2f;
		constexpr float Tolerance = 1.e-4f;

		It("raises pink first after a refresh, then yellow", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			int32 ArrivalTick = INDEX_NONE;
			for (int32 TickIndex = 0; TickIndex < 120 && Bar.GetDelayed() < 1.f - Tolerance; ++TickIndex)
			{
				Bar.Advance(1.f, Tick, TrueRise, DelayedRise);
				if (Bar.GetTrue() < 1.f - Tolerance)
				{
					TestEqual(TEXT("yellow waits while pink rises"), Bar.GetDelayed(), 0.f, Tolerance);
				}
				else if (ArrivalTick == INDEX_NONE)
				{
					ArrivalTick = TickIndex;
				}
				TestTrue(TEXT("yellow is never above pink"), Bar.GetDelayed() <= Bar.GetTrue() + Tolerance);
			}
			TestTrue(TEXT("pink arrives"), ArrivalTick != INDEX_NONE);
			TestEqual(TEXT("yellow reaches pink"), Bar.GetDelayed(), 1.f, Tolerance);
		});

		It("keeps yellow at or below pink through refreshes and a countdown", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			float TrueRatio = 0.f;
			float HighestPink = 0.f;
			float HighestYellow = 0.f;
			for (int32 TickIndex = 0; TickIndex < 600; ++TickIndex)
			{
				const bool bRefresh = TickIndex % 70 == 0;
				TrueRatio = bRefresh ? 1.f : FMath::Max(0.f, TrueRatio - Tick / 3.f);
				Bar.Advance(TrueRatio, Tick, TrueRise, DelayedRise);
				if (!TestTrue(TEXT("yellow is never above pink"), Bar.GetDelayed() <= Bar.GetTrue() + Tolerance))
				{
					return;
				}
				TestTrue(TEXT("pink never passes the true value"), Bar.GetTrue() <= TrueRatio + Tolerance);
				HighestPink = FMath::Max(HighestPink, Bar.GetTrue());
				HighestYellow = FMath::Max(HighestYellow, Bar.GetDelayed());
			}
			TestTrue(TEXT("pink reached the full bar"), HighestPink > 0.95f);
			TestTrue(TEXT("yellow rose in the sequence"), HighestYellow > 0.5f);
		});

		It("makes pink and yellow equal the true value while counting down", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			for (int32 TickIndex = 0; TickIndex < 120; ++TickIndex)
			{
				Bar.Advance(1.f, Tick, TrueRise, DelayedRise);
			}
			float TrueRatio = 1.f;
			for (int32 TickIndex = 0; TickIndex < 60; ++TickIndex)
			{
				TrueRatio -= 0.005f;
				Bar.Advance(TrueRatio, Tick, TrueRise, DelayedRise);
				TestEqual(TEXT("pink follows the true value"), Bar.GetTrue(), TrueRatio, Tolerance);
				TestEqual(TEXT("yellow equals pink"), Bar.GetDelayed(), TrueRatio, Tolerance);
			}
		});

		It("lets pink go first again when a refresh comes while yellow is rising", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			for (int32 TickIndex = 0; TickIndex < 20 && Bar.GetDelayed() < 0.3f; ++TickIndex)
			{
				Bar.Advance(1.f, Tick, TrueRise, DelayedRise);
			}
			const float YellowBeforeCountdown = Bar.GetDelayed();
			if (!TestTrue(TEXT("yellow is part way"), YellowBeforeCountdown > 0.f && YellowBeforeCountdown < 1.f))
			{
				return;
			}

			Bar.Advance(0.5f, Tick, TrueRise, DelayedRise);
			TestEqual(TEXT("pink drops to the true value at once"), Bar.GetTrue(), 0.5f, Tolerance);
			const float YellowAfterDrop = Bar.GetDelayed();
			TestTrue(TEXT("yellow only drops by the min rule"), YellowAfterDrop >= FMath::Min(YellowBeforeCountdown, 0.5f) - Tolerance && YellowAfterDrop <= 0.5f + Tolerance);

			bool bYellowMovedBeforePink = false;
			for (int32 TickIndex = 0; TickIndex < 60 && Bar.GetTrue() < 1.f - Tolerance; ++TickIndex)
			{
				const float YellowBefore = Bar.GetDelayed();
				Bar.Advance(1.f, Tick, TrueRise, DelayedRise);
				if (Bar.GetTrue() < 1.f - Tolerance && Bar.GetDelayed() > YellowBefore + Tolerance)
				{
					bYellowMovedBeforePink = true;
				}
			}
			TestFalse(TEXT("yellow waits for pink"), bYellowMovedBeforePink);
			TestEqual(TEXT("pink arrived"), Bar.GetTrue(), 1.f, Tolerance);
		});

		It("is empty at a true value of 0", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			Bar.Advance(0.f, Tick, TrueRise, DelayedRise);
			TestEqual(TEXT("pink from empty"), Bar.GetTrue(), 0.f, Tolerance);
			TestEqual(TEXT("yellow from empty"), Bar.GetDelayed(), 0.f, Tolerance);

			for (int32 TickIndex = 0; TickIndex < 120; ++TickIndex)
			{
				Bar.Advance(1.f, Tick, TrueRise, DelayedRise);
			}
			TestEqual(TEXT("both were full"), Bar.GetDelayed(), 1.f, Tolerance);
			Bar.Advance(0.f, Tick, TrueRise, DelayedRise);
			TestEqual(TEXT("pink from full"), Bar.GetTrue(), 0.f, Tolerance);
			TestEqual(TEXT("yellow from full"), Bar.GetDelayed(), 0.f, Tolerance);
		});

		It("jumps in one tick when the rise times are 0", [this]()
		{
			FSKKBHudComboTimerBar Bar;
			Bar.Advance(1.f, Tick, 0.f, 0.f);
			TestEqual(TEXT("pink jumps"), Bar.GetTrue(), 1.f, Tolerance);
			TestEqual(TEXT("yellow jumps"), Bar.GetDelayed(), 1.f, Tolerance);
		});
	});

	Describe("a score drain", [this]()
	{
		BeforeEach([this]()
		{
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
				// BeginPlay queues a reset notice for the first drain; these tests start with an empty queue.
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
		});

		It("copies the combo state", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);

			const FSKKBHudComboFrame Frame = Gather();
			TestEqual(TEXT("the pool"), Frame.Pool, 200.0);
			TestEqual(TEXT("the multiplier"), Frame.Mult, 1.25f);
			TestEqual(TEXT("the multiplier cap"), Frame.MultMax, 5.f);
			TestEqual(TEXT("the combo window left"), Frame.ComboTimeLeft, 3.f);
			TestEqual(TEXT("the combo window"), Frame.ComboWindowSeconds, 3.f);
			TestTrue(TEXT("the combo is open"), Frame.bComboActive);
		});

		It("has no open combo without events", [this]()
		{
			const FSKKBHudComboFrame Frame = Gather();
			TestFalse(TEXT("no combo, so the row is hidden"), Frame.bComboActive);
			TestEqual(TEXT("no lines"), Frame.NewEvents.Num(), 0);
			TestFalse(TEXT("no settle"), Frame.Settle.IsSet());
			TestFalse(TEXT("no reset"), Frame.bReset);
		});

		It("maps events", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			// Two deliveries, so the chain cannot pass on FHudEventLine's default of 1.
			Component->EmitEventForDebug(ESKKBScoreEventKind::Delivery);
			Component->EmitEventForDebug(ESKKBScoreEventKind::Delivery);
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);
			Component->EmitEventForDebug(ESKKBScoreEventKind::Drift);

			const FSKKBHudComboFrame Frame = Gather();
			if (TestEqual(TEXT("one line per event"), Frame.NewEvents.Num(), 5))
			{
				const ESKKBScoreEventKind ScoreKinds[] = {
					ESKKBScoreEventKind::Delivery,
					ESKKBScoreEventKind::Delivery,
					ESKKBScoreEventKind::NearMiss,
					ESKKBScoreEventKind::SharpTurn,
					ESKKBScoreEventKind::Drift,
				};
				const float Bases[] = { 400.f, 800.f, 200.f, 100.f, 50.f };
				for (int32 Index = 0; Index < Frame.NewEvents.Num(); ++Index)
				{
					const FHudEventLine& Line = Frame.NewEvents[Index];
					const EHudEventKind ExpectedKind = ScoreKinds[Index] == ESKKBScoreEventKind::Delivery
						? EHudEventKind::Delivery
						: EHudEventKind::NearMiss;
					TestEqual(TEXT("the line's base"), Line.Base, Bases[Index]);
					TestEqualSensitive(TEXT("the line's label"), Line.Label, ScoreCombo::LabelFor(ScoreKinds[Index], false));
					TestEqual(TEXT("the line's kind"),
						static_cast<int32>(Line.Kind), static_cast<int32>(ExpectedKind));
				}
				TestEqual(TEXT("the first delivery's chain"), Frame.NewEvents[0].Chain, 1);
				TestEqual(TEXT("the second delivery's chain"), Frame.NewEvents[1].Chain, 2);
			}
		});

		It("maps a settle", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->SettleForDebug(ESKKBSettleKind::Auto);

			const FSKKBHudComboFrame Settled = Gather();
			if (TestTrue(TEXT("the settle is shown with its own drain"), Settled.Settle.IsSet()))
			{
				TestEqual(TEXT("the settle's score"), Settled.Settle->Score, 250.f);
				TestFalse(TEXT("an auto settle is not an interrupt"), Settled.Settle->bInterrupt);
			}
			TestEqual(TEXT("the event before the settle came with it"), Settled.NewEvents.Num(), 1);
			TestFalse(TEXT("the boundary's combo is closed"), Settled.bComboActive);

			TestFalse(TEXT("the settle is shown once"), Gather().Settle.IsSet());
		});

		It("keeps order across a settle", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->SettleForDebug(ESKKBSettleKind::Auto);
			Component->EmitEventForDebug(ESKKBScoreEventKind::SharpTurn);

			const FSKKBHudComboFrame First = Gather();
			TestTrue(TEXT("the first drain stops at the settle"), First.Settle.IsSet());
			TestEqual(TEXT("only the event before the settle came"), First.NewEvents.Num(), 1);
			// The live state has the sharp turn's pool and mult; the settle's boundary must not.
			TestEqual(TEXT("the boundary's pool"), First.Pool, 0.0);
			TestEqual(TEXT("the boundary's multiplier"), First.Mult, 1.f);

			const FSKKBHudComboFrame Second = Gather();
			TestFalse(TEXT("the settle is not repeated"), Second.Settle.IsSet());
			if (TestEqual(TEXT("the event after the settle comes now"), Second.NewEvents.Num(), 1))
			{
				TestEqual(TEXT("the later event's kind"),
					static_cast<int32>(Second.NewEvents[0].Kind), static_cast<int32>(EHudEventKind::NearMiss));
			}
		});

		It("maps an interrupt and a reset", [this]()
		{
			USKKBScoreComponent* Component = Score();
			if (!TestNotNull(TEXT("score component"), Component))
			{
				return;
			}
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->SettleForDebug(ESKKBSettleKind::Interrupt);

			const FSKKBHudComboFrame Interrupted = Gather();
			if (TestTrue(TEXT("the interrupt is shown"), Interrupted.Settle.IsSet()))
			{
				TestTrue(TEXT("an interrupt settle says so"), Interrupted.Settle->bInterrupt);
			}

			// A reset clears what was pending and comes first; the combo settled after it comes on the next drain.
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->SettleForDebug(ESKKBSettleKind::Auto);
			Ship->OnReset.Broadcast();
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			Component->SettleForDebug(ESKKBSettleKind::Auto);

			const FSKKBHudComboFrame Reset = Gather();
			TestTrue(TEXT("the reset is shown"), Reset.bReset);
			TestFalse(TEXT("the reset drain stops before the settle"), Reset.Settle.IsSet());

			const FSKKBHudComboFrame Settled = Gather();
			TestFalse(TEXT("the reset is shown once"), Settled.bReset);
			TestTrue(TEXT("the settle after the reset"), Settled.Settle.IsSet());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
