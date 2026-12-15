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

	/**
	 * The feel numbers the rider specs build their tunings from, and the only feel numbers a behaviour spec reads.
	 * This is the specs' own table, not a copy that must follow the C++ defaults: a designer retuning a default after
	 * a playtest must not change what a behaviour spec means. SKKBExpresswayTuningDefaults.spec.cpp is where the C++
	 * defaults themselves are pinned.
	 */
	struct FExpresswayTestFeel
	{
		float MaxPullAccelMs2 = 60.f;
		float MaxPullSpeedMs = 30.f;
		float CenteringTimeS = 1.f;
		float CenteringLeadS = 0.3f;
		float FlowAccelMs2 = 250.f;
		float FlowTopSpeedMs = 372.f;
		float AlignAssist = 0.5f;
		float AlignFullErrorDeg = 10.f;
		float StrafeSpeedMs = 100.f;
		float StrafeAccelMs2 = 120.f;
		float ExitGlideRateMs2 = 360.f;
		float SideExitFadeS = 3.f;
		float HitRecoveryHalfLifeS = 0.3f;
	};

	/** The one feel table the rider specs' tunings and expectations read. */
	inline const FExpresswayTestFeel& FeelDefaults()
	{
		static const FExpresswayTestFeel TestFeel;
		return TestFeel;
	}

	/**
	 * A transient tuning with every feel field and the pull curve set from the specs' own table; remembered for
	 * AfterEach to discard. Nothing here reads the class defaults, so a default change cannot retune a spec's case.
	 */
	inline USKKBExpresswayTuning* MakeTuning(UObject* Outer, TArray<TObjectPtr<USKKBExpresswayTuning>>& OutTunings)
	{
		USKKBExpresswayTuning* Tuning = NewObject<USKKBExpresswayTuning>(Outer);
		const FExpresswayTestFeel& TestFeel = FeelDefaults();
		Tuning->MaxPullAccelMs2 = TestFeel.MaxPullAccelMs2;
		Tuning->MaxPullSpeedMs = TestFeel.MaxPullSpeedMs;
		Tuning->CenteringTimeS = TestFeel.CenteringTimeS;
		Tuning->CenteringLeadS = TestFeel.CenteringLeadS;
		Tuning->FlowAccelMs2 = TestFeel.FlowAccelMs2;
		Tuning->FlowTopSpeedMs = TestFeel.FlowTopSpeedMs;
		Tuning->AlignAssist = TestFeel.AlignAssist;
		Tuning->AlignFullErrorDeg = TestFeel.AlignFullErrorDeg;
		Tuning->StrafeSpeedMs = TestFeel.StrafeSpeedMs;
		Tuning->StrafeAccelMs2 = TestFeel.StrafeAccelMs2;
		Tuning->ExitGlideRateMs2 = TestFeel.ExitGlideRateMs2;
		Tuning->SideExitFadeS = TestFeel.SideExitFadeS;
		Tuning->HitRecoveryHalfLifeS = TestFeel.HitRecoveryHalfLifeS;
		if (FRichCurve* const PullCurve = Tuning->PullCurve.GetRichCurve())
		{
			// The tests' own pull curve: the same shape the designers' asset uses, set here so no spec reads the C++
			// default curve.
			PullCurve->Reset();
			PullCurve->AddKey(0.0f, 0.0f);
			PullCurve->AddKey(0.5f, 0.25f);
			PullCurve->AddKey(1.0f, 1.0f);
		}
		OutTunings.Add(Tuning);
		return Tuning;
	}

	/**
	 * Spawns with construction deferred, so Tuning and the gates are set before OnConstruction places the tube. The
	 * gates are in the actor's own frame; with the identity spawn transform they are world centimetres. Configure runs
	 * after the helper's own assignments and before FinishSpawning, so a test's own shape reaches construction.
	 */
	inline ASKKBExpressway* SpawnExpressway(UWorld* World, const FVector& GateACm, const FVector& GateBCm,
		USKKBExpresswayTuning* Tuning, TFunction<void(ASKKBExpressway&)> Configure = nullptr)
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
		if (Configure)
		{
			Configure(*Expressway);
		}
		Expressway->FinishSpawning(FTransform::Identity);
		return Expressway;
	}

	/** One sample as StepFromShip would fill it: position cm, velocity cm/s, the ship's 60 m/s limit. */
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
