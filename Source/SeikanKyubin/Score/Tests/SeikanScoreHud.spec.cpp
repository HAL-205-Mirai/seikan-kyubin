#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Score/SeikanScoreComponent.h"
#include "Score/SeikanScoreHud.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SeikanShipPawn.h"
#include "UI/HudTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanScoreHudSpec, "SeikanKyubin.Score.Hud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASeikanShipPawn* Ship = nullptr;

	USeikanScoreComponent* Score() const
	{
		return Ship ? Ship->GetScoreComponent() : nullptr;
	}

	/** One HUD gather through the HUD's entry point. */
	FHudFrameInput Gather()
	{
		FHudFrameInput Out;
		if (USeikanScoreComponent* Component = Score())
		{
			SeikanScoreHud::FillFrame(*Component, Out);
		}
		return Out;
	}

END_DEFINE_SPEC(FSeikanScoreHudSpec)

void FSeikanScoreHudSpec::Define()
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
			// BeginPlay queues a reset notice for the first gather; these tests start with an empty queue.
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

	It("copies the snapshot", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);

		const FHudFrameInput Frame = Gather();
		TestEqual(TEXT("the pool"), Frame.Pool, 200);
		TestEqual(TEXT("the multiplier"), Frame.Mult, 1.25f);
		TestEqual(TEXT("the multiplier cap"), Frame.MultMax, 5.f);
		TestEqual(TEXT("the combo window left"), Frame.ComboTimeLeft, 3.f);
		TestEqual(TEXT("the combo window"), Frame.ComboWindowSeconds, 3.f);
		TestEqual(TEXT("the energy"), Frame.Energy01, 0.2f);
		TestTrue(TEXT("the combo is open"), Frame.bComboActive);
		TestEqual(TEXT("nothing has been paid out yet"), Frame.Score, 0.f);
	});

	It("maps events", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		// Two deliveries, so the chain cannot pass on FHudEventLine's default of 1.
		Component->EmitEventForDebug(ESeikanScoreEventKind::Delivery);
		Component->EmitEventForDebug(ESeikanScoreEventKind::Delivery);
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->EmitEventForDebug(ESeikanScoreEventKind::SharpTurn);
		Component->EmitEventForDebug(ESeikanScoreEventKind::Drift);

		const FHudFrameInput Frame = Gather();
		if (TestEqual(TEXT("one line per event"), Frame.NewEvents.Num(), 5))
		{
			const ESeikanScoreEventKind ScoreKinds[] = {
				ESeikanScoreEventKind::Delivery,
				ESeikanScoreEventKind::Delivery,
				ESeikanScoreEventKind::NearMiss,
				ESeikanScoreEventKind::SharpTurn,
				ESeikanScoreEventKind::Drift,
			};
			const float Bases[] = { 400.f, 800.f, 200.f, 100.f, 50.f };
			for (int32 Index = 0; Index < Frame.NewEvents.Num(); ++Index)
			{
				const FHudEventLine& Line = Frame.NewEvents[Index];
				const EHudEventKind ExpectedKind = ScoreKinds[Index] == ESeikanScoreEventKind::Delivery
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

	It("writes score and settle together", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);

		const FHudFrameInput Settled = Gather();
		TestTrue(TEXT("the settle is shown with its own gather"), Settled.bSettle);
		TestEqual(TEXT("the total already includes the settle"), Settled.Score, 250.f);
		TestEqual(TEXT("the settle's score"), Settled.Settle.Score, 250.f);
		TestFalse(TEXT("an auto settle is not an interrupt"), Settled.Settle.bInterrupt);
		TestEqual(TEXT("the event before the settle came with it"), Settled.NewEvents.Num(), 1);

		const FHudFrameInput Next = Gather();
		TestFalse(TEXT("the settle is shown once"), Next.bSettle);
		TestEqual(TEXT("the total is unchanged"), Next.Score, 250.f);
	});

	It("stays coherent over two settles", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);

		const FHudFrameInput First = Gather();
		TestTrue(TEXT("the first settle"), First.bSettle);
		TestEqual(TEXT("the first settle's total"), First.Score, 250.f);
		TestEqual(TEXT("the first settle's score"), First.Settle.Score, 250.f);

		const FHudFrameInput Second = Gather();
		TestTrue(TEXT("the second settle"), Second.bSettle);
		TestEqual(TEXT("the second settle's total"), Second.Score, 500.f);
		TestEqual(TEXT("the second settle's score"), Second.Settle.Score, 250.f);
	});

	It("keeps order across a settle", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);
		Component->EmitEventForDebug(ESeikanScoreEventKind::SharpTurn);

		const FHudFrameInput First = Gather();
		TestTrue(TEXT("the first gather stops at the settle"), First.bSettle);
		TestEqual(TEXT("only the event before the settle came"), First.NewEvents.Num(), 1);
		TestEqual(TEXT("the total at the settle"), First.Score, 250.f);
		// The live state has the sharp turn's pool, mult and open combo; the settle's boundary must not.
		TestEqual(TEXT("the boundary's pool"), First.Pool, 0);
		TestEqual(TEXT("the boundary's multiplier"), First.Mult, 1.f);
		TestFalse(TEXT("the boundary's combo is closed"), First.bComboActive);

		const FHudFrameInput Second = Gather();
		TestFalse(TEXT("the settle is not repeated"), Second.bSettle);
		if (TestEqual(TEXT("the event after the settle comes now"), Second.NewEvents.Num(), 1))
		{
			TestEqual(TEXT("the later event's kind"),
				static_cast<int32>(Second.NewEvents[0].Kind), static_cast<int32>(EHudEventKind::NearMiss));
		}
	});

	It("maps an interrupt and a reset", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Interrupt);

		const FHudFrameInput Interrupted = Gather();
		TestTrue(TEXT("the interrupt is shown"), Interrupted.bSettle);
		TestTrue(TEXT("an interrupt settle says so"), Interrupted.Settle.bInterrupt);
		TestEqual(TEXT("the interrupt's total"), Interrupted.Score, 250.f);

		// A reset clears what was pending and comes first; the combo settled after it comes on the next gather.
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);
		Ship->OnReset.Broadcast();
		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);

		const FHudFrameInput Reset = Gather();
		TestTrue(TEXT("the reset is shown"), Reset.bReset);
		TestFalse(TEXT("the reset gather stops before the settle"), Reset.bSettle);
		TestEqual(TEXT("the reset's total"), Reset.Score, 0.f);
		TestEqual(TEXT("the reset's energy"), Reset.Energy01, 0.f);

		const FHudFrameInput Settled = Gather();
		TestFalse(TEXT("the reset is shown once"), Settled.bReset);
		TestTrue(TEXT("the settle after the reset"), Settled.bSettle);
		TestEqual(TEXT("the settle after the reset's total"), Settled.Score, 250.f);
	});

	It("the controller gathers from its ship", [this]()
	{
		USeikanScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component) || !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		ASKKBPlayerController* Controller = World ? World->SpawnActor<ASKKBPlayerController>() : nullptr;
		if (!TestNotNull(TEXT("controller"), Controller))
		{
			return;
		}
		Controller->Possess(Ship);
		TestTrue(TEXT("the controller possesses the ship"), Controller->GetPawn() == Ship);

		Component->EmitEventForDebug(ESeikanScoreEventKind::NearMiss);
		Component->SettleForDebug(ESeikanSettleKind::Auto);

		FHudFrameInput Frame;
		Controller->GatherHudFrame(Frame);
		TestTrue(TEXT("the controller shows the ship's settle"), Frame.bSettle);
		TestEqual(TEXT("the controller shows the ship's score"), Frame.Score, 250.f);
		TestEqual(TEXT("the controller shows the ship's event"), Frame.NewEvents.Num(), 1);
	});

	It("starts the first gather from the real energy and a reset", [this]()
	{
		ASeikanShipPawn* FreshShip = SeikanScoreTest::SpawnShip(World);
		USeikanScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
		if (!TestNotNull(TEXT("fresh ship"), FreshShip) || !TestNotNull(TEXT("fresh score component"), FreshScore))
		{
			return;
		}
		FreshShip->DispatchBeginPlay();

		FHudFrameInput FirstFrame;
		SeikanScoreHud::FillFrame(*FreshScore, FirstFrame);
		TestTrue(TEXT("the first gather resets the HUD"), FirstFrame.bReset);
		TestEqual(TEXT("the first gather shows the real energy"), FirstFrame.Energy01, 0.f);
		TestEqual(TEXT("the first gather shows no score"), FirstFrame.Score, 0.f);
		TestTrue(TEXT("the reset replaces the frame's full energy bar"),
			!FMath::IsNearlyEqual(FHudFrameInput().Energy01, FirstFrame.Energy01));

		FHudFrameInput SecondFrame;
		SeikanScoreHud::FillFrame(*FreshScore, SecondFrame);
		TestFalse(TEXT("the next gather is normal"), SecondFrame.bReset);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
