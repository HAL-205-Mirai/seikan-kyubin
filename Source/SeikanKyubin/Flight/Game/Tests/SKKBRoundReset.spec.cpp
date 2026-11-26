#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBRoundResetSpec, "SKKB.GameRound.Reset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	const FVector SpawnLocation = FVector(5000.0, 0.0, 0.0);

	/** A world with the game state and player 0's ship, both begun, the ship spawned at SpawnLocation. */
	bool SpawnPlayWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("world"), World))
		{
			return false;
		}
		World->InitializeActorsForPlay(FURL());
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(SpawnLocation));
		if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("ship"), Ship))
		{
			return false;
		}
		World->SetGameState(GameState);
		World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity)->Possess(Ship);
		Ship->DispatchBeginPlay();
		GameState->DispatchBeginPlay();
		return true;
	}

END_DEFINE_SPEC(FSKKBRoundResetSpec)

void FSKKBRoundResetSpec::Define()
{
	AfterEach([this]()
	{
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

		Ship->SetActorLocation(FVector(-8000.0, 3000.0, 500.0));

		GameState->ResetRound();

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
