#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Ship/SKKBShipPawn.h"

/**
 * The expressway rider spec's shared world setup and helpers. The bare game world and the manual BeginPlay follow the
 * score spec's own helper (ScoreTestWorld.h): the world runs no async physics, so every frame's sample is injected
 * through StepRide and the pawn's public getters read the levers it set.
 */
namespace SKKBExpresswayTest
{
	/** A bare game world: no game mode and no player controller. The spec destroys it in AfterEach. */
	inline UWorld* CreateWorld()
	{
		return UWorld::CreateWorld(EWorldType::Game, false);
	}

	/**
	 * Initializes the world's actors for play. Without it AActor::ProcessEvent drops a delegate-dispatched UFUNCTION
	 * call, so the component's OnContact binding would never see the ship's hits.
	 */
	inline void InitializeActorsForPlay(UWorld* World)
	{
		if (World)
		{
			World->InitializeActorsForPlay(FURL());
		}
	}

	/** Spawns the game ship; nullptr when the world is gone. */
	inline ASKKBShipPawn* SpawnShip(UWorld* World)
	{
		return World ? World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity) : nullptr;
	}

	/** The ship's expressway rider; nullptr without a ship. */
	inline USKKBExpresswayRiderComponent* GetRider(ASKKBShipPawn* Ship)
	{
		return Ship ? Ship->ExpresswayRider.Get() : nullptr;
	}

	/** A transient tuning asset that starts at the class defaults; remembered for AfterEach to discard. */
	inline USKKBExpresswayTuning* MakeTuning(UObject* Outer, TArray<TObjectPtr<USKKBExpresswayTuning>>& OutTunings)
	{
		USKKBExpresswayTuning* Tuning = NewObject<USKKBExpresswayTuning>(Outer);
		OutTunings.Add(Tuning);
		return Tuning;
	}

	/**
	 * Spawns with construction deferred, so Tuning and the gates are set before OnConstruction places the tube. The
	 * gates are in the actor's own frame; with the identity spawn transform they are world centimetres.
	 */
	inline ASKKBExpressway* SpawnExpressway(UWorld* World, const FVector& GateACm, const FVector& GateBCm,
		USKKBExpresswayTuning* Tuning)
	{
		if (!World)
		{
			return nullptr;
		}
		ASKKBExpressway* Expressway =
			World->SpawnActorDeferred<ASKKBExpressway>(ASKKBExpressway::StaticClass(), FTransform::Identity);
		if (!Expressway)
		{
			return nullptr;
		}
		Expressway->GateA = GateACm;
		Expressway->GateB = GateBCm;
		Expressway->Tuning = Tuning;
		Expressway->FinishSpawning(FTransform::Identity);
		return Expressway;
	}

	/** One sample as TickComponent would fill it: position cm, velocity cm/s, the ship's 60 m/s limit. */
	inline FSKKBExpresswaySample MakeSample(const FVector& PositionCm,
		const FVector& VelocityCmS = FVector::ZeroVector)
	{
		FSKKBExpresswaySample Sample;
		Sample.PositionCm = PositionCm;
		Sample.VelocityCmS = VelocityCmS;
		Sample.Nose = FVector::ForwardVector;
		Sample.LimitMs = 60.0;
		return Sample;
	}

	/** The sample with the carried velocities physics last published, m/s. */
	inline FSKKBExpresswaySample WithCarries(FSKKBExpresswaySample Sample, const FVector& FlowCarryMs,
		const FVector& PullCarryMs, const FVector& TotalCarryMs)
	{
		Sample.FlowCarryMs = FlowCarryMs;
		Sample.PullCarryMs = PullCarryMs;
		Sample.TotalCarryMs = TotalCarryMs;
		return Sample;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
