#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/SKKBScoreHud.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/HudTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBScoreHudSpec, "SKKB.Score.Hud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;

	USKKBScoreComponent* Score() const
	{
		return Ship ? Ship->GetScoreComponent() : nullptr;
	}

	/** One HUD gather through the HUD's entry point. */
	FHudFrameInput Gather()
	{
		FHudFrameInput Out;
		if (USKKBScoreComponent* Component = Score())
		{
			SKKBScoreHud::FillFrame(*Component, Out);
		}
		return Out;
	}

END_DEFINE_SPEC(FSKKBScoreHudSpec)

void FSKKBScoreHudSpec::Define()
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
		USKKBScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);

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

	It("leaves the notice queue to the new HUD", [this]()
	{
		USKKBScoreComponent* Component = Score();
		if (!TestNotNull(TEXT("score component"), Component))
		{
			return;
		}
		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Component->SettleForDebug(ESKKBSettleKind::Auto);

		const FHudFrameInput Frame = Gather();
		TestEqual(TEXT("no event line"), Frame.NewEvents.Num(), 0);
		TestFalse(TEXT("no settle"), Frame.bSettle);
		TestFalse(TEXT("no reset"), Frame.bReset);
		TestEqual(TEXT("the total is the live one"), Frame.Score, 250.f);

		const FSKKBScoreDrain Drain = Component->TakeNotices();
		TestEqual(TEXT("both notices are still queued"), Drain.Notices.Num(), 2);
	});

	It("the controller gathers from its ship", [this]()
	{
		USKKBScoreComponent* Component = Score();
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

		Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
		Component->SettleForDebug(ESKKBSettleKind::Auto);

		FHudFrameInput Frame;
		Controller->GatherHudFrame(Frame);
		TestEqual(TEXT("the controller shows the ship's score"), Frame.Score, 250.f);
		TestEqual(TEXT("the controller leaves the notices"), Component->TakeNotices().Notices.Num(), 2);
	});

	It("shows the real energy and no score at the start", [this]()
	{
		ASKKBShipPawn* FreshShip = SKKBScoreTest::SpawnShip(World);
		USKKBScoreComponent* FreshScore = FreshShip ? FreshShip->GetScoreComponent() : nullptr;
		if (!TestNotNull(TEXT("fresh ship"), FreshShip) || !TestNotNull(TEXT("fresh score component"), FreshScore))
		{
			return;
		}
		FreshShip->DispatchBeginPlay();

		FHudFrameInput FirstFrame;
		SKKBScoreHud::FillFrame(*FreshScore, FirstFrame);
		TestEqual(TEXT("the real energy"), FirstFrame.Energy01, 0.f);
		TestEqual(TEXT("no score"), FirstFrame.Score, 0.f);
		TestTrue(TEXT("the real energy replaces the frame's full energy bar"),
			!FMath::IsNearlyEqual(FHudFrameInput().Energy01, FirstFrame.Energy01));
		TestEqual(TEXT("the start reset is still queued"), FreshScore->TakeNotices().Notices.Num(), 1);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
