#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "FlightShipEvents.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBExpresswayRiderSpec, "SKKB.Expressway.Rider",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBExpresswayRiderComponent* Rider = nullptr;

	/** The transient tunings this test made; AfterEach discards them. */
	TArray<TObjectPtr<USKKBExpresswayTuning>> TempTunings;

	/** A transient tuning that starts at the class defaults. */
	USKKBExpresswayTuning* MakeTuning()
	{
		return SKKBExpresswayTest::MakeTuning(GetTransientPackage(), TempTunings);
	}

	/** Spawns an expressway on the given world gates with Tuning set before construction. */
	ASKKBExpressway* SpawnExpressway(const FVector& GateACm, const FVector& GateBCm, USKKBExpresswayTuning* Tuning)
	{
		return SKKBExpresswayTest::SpawnExpressway(World, GateACm, GateBCm, Tuning);
	}

	/** A sample's lateral offset, cm: 5 m outside the class-default corridor, inside the 80 m field. */
	static double OutsideCorridorCm()
	{
		return (static_cast<double>(GetDefault<USKKBExpresswayTuning>()->TubeRadiusM) + 5.0) * 100.0;
	}

	/** One frame: the hand-made sample through the ride, its output returned. */
	FSKKBExpresswayOutput Step(const FSKKBExpresswaySample& Sample)
	{
		return Rider->StepRide(Sample);
	}

	/** The frame's output says the flow carries nothing. */
	void ExpectNoFlowOrder(const TCHAR* What, const FSKKBExpresswayOutput& Output)
	{
		TestFalse(*FString::Printf(TEXT("%s: flow order inactive"), What), Output.Flow.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(*FString::Printf(TEXT("%s: the ship has no flow carry"), What),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
	}

	/** Everything a respawn or teleport must clear, read from the rider and the ship's public getters. */
	void ExpectCleared(const TCHAR* What)
	{
		TestEqual(*FString::Printf(TEXT("%s: ride free"), What), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestEqual(*FString::Printf(TEXT("%s: flow none"), What), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestNull(*FString::Printf(TEXT("%s: no expressway"), What), Rider->GetExpressway());
		TestFalse(*FString::Printf(TEXT("%s: not recovering"), What), Rider->IsRecoveringFromHit());
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(*FString::Printf(TEXT("%s: flow carry cleared"), What),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(*FString::Printf(TEXT("%s: pull carry cleared"), What),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		float SpeedMs = 0.f;
		float OverrideRateMs2 = 0.f;
		TestFalse(*FString::Printf(TEXT("%s: speed override cleared"), What),
			Ship->GetSpeedOverride(SpeedMs, OverrideRateMs2));
		TestEqual(*FString::Printf(TEXT("%s: input unblocked"), What), Ship->GetBlockedInput(), 0);
	}

	/** Puts the rider into one of the reset test's states: 0 Captured, 1 Riding, 2 GateCooldown, 3 SideFade, 4 recovery. */
	bool EnterResetStage(int32 Stage)
	{
		Rider->ResetRide();
		if (Stage == 0)
		{
			Rider->StepRide(SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0)));
			return Rider->GetRide() == ESKKBExpresswayRide::Captured;
		}
		Rider->StepRide(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		if (Stage == 1)
		{
			return Rider->GetRide() == ESKKBExpresswayRide::Riding;
		}
		if (Stage == 2)
		{
			Rider->StepRide(SKKBExpresswayTest::WithCarries(
				SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
				FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
			return Rider->GetRide() == ESKKBExpresswayRide::GateCooldown;
		}
		if (Stage == 3)
		{
			Rider->StepRide(SKKBExpresswayTest::WithCarries(
				SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
				FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
			return Rider->GetFlow() == ESKKBExpresswayFlow::SideFade;
		}
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		HitSample.bHit = true;
		Rider->StepRide(HitSample);
		return Rider->IsRecoveringFromHit();
	}

	/** True when the state's levers are set, so the relocation's clear is visible. */
	bool ResetStageLeversSet(int32 Stage)
	{
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		if (Stage == 0)
		{
			return Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2);
		}
		if (Stage == 1)
		{
			return Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2)
				&& Ship->GetBlockedInput() != 0;
		}
		if (Stage == 2 || Stage == 3)
		{
			return Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2);
		}
		float SpeedMs = 0.f;
		return Ship->GetSpeedOverride(SpeedMs, RateMs2);
	}

END_DEFINE_SPEC(FSKKBExpresswayRiderSpec)

void FSKKBExpresswayRiderSpec::Define()
{
	BeforeEach([this]()
	{
		World = SKKBExpresswayTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		SKKBExpresswayTest::InitializeActorsForPlay(World);
		Ship = SKKBExpresswayTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->DispatchBeginPlay();
		Rider = SKKBExpresswayTest::GetRider(Ship);
		TestNotNull(TEXT("the ship has its expressway rider"), Rider);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
			World = nullptr;
		}
		Ship = nullptr;
		Rider = nullptr;
		for (USKKBExpresswayTuning* Tuning : TempTunings)
		{
			Tuning->MarkAsGarbage();
		}
		TempTunings.Reset();
	});

	It("pulls a ship at rest beside the corridor", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const FSKKBExpresswayOutput Output =
			Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 4000.0, 0.0)));
		TestEqual(TEXT("captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the expressway owns the ship"), Rider->GetExpressway() == Expressway);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		TestEqual(TEXT("the pull aims at the axis"), Output.Pull.TargetMs, FVector(0.0, -30.0, 0.0), 1.0e-3);
		TestTrue(TEXT("the pull has a rate"), Output.Pull.RateMs2 > 0.f);
		ExpectNoFlowOrder(TEXT("beside the corridor"), Output);
		TestEqual(TEXT("no flow state"), Rider->GetFlow(), ESKKBExpresswayFlow::None);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the pull order"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestEqual(TEXT("the ship's pull target"), Target, FVector(0.0, -30.0, 0.0), 1.0e-3);
	});

	It("sucks a ship at rest in front of gate A through the gate", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FVector(-4000.0, 0.0, 0.0)));
		TestEqual(TEXT("captured 40 m in front of the gate"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		TestEqual(TEXT("the pull draws the ship to gate A"), Output.Pull.TargetMs, FVector(30.0, 0.0, 0.0), 1.0e-3);
		TestTrue(TEXT("the pull has a rate"), Output.Pull.RateMs2 > 0.f);

		Output = Step(SKKBExpresswayTest::MakeSample(FVector(-100.0, 0.0, 0.0)));
		TestEqual(TEXT("still captured at the gate"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is still active"), Output.Pull.bActive);
		TestEqual(TEXT("the pull still draws it through the gate"), Output.Pull.TargetMs, FVector(30.0, 0.0, 0.0), 1.0e-3);
		TestTrue(TEXT("the pull still has a rate"), Output.Pull.RateMs2 > 0.f);
	});

	It("rides the flow in the corridor and blocks the afterburner and handbrake", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const FSKKBExpresswayOutput Output = Step(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow is riding"), Rider->GetFlow(), ESKKBExpresswayFlow::Ride);
		TestTrue(TEXT("the flow order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the flow target"), Output.Flow.TargetMs, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the flow acceleration"), Output.Flow.RateMs2, 250.f, 1.0e-3f);
		TestTrue(TEXT("the input block is on"), Output.bBlockInput);
		const int32 Blocked = Ship->GetBlockedInput();
		TestTrue(TEXT("the afterburner is blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Afterburner)) != 0);
		TestTrue(TEXT("the handbrake is blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Handbrake)) != 0);
		TestTrue(TEXT("the throttle is not blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Throttle)) == 0);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the flow order"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's flow target"), Target, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the ship's flow rate"), RateMs2, 250.f, 1.0e-3f);
	});

	It("fades the flow sideways when the ship leaves the corridor", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		const FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow fades sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestTrue(TEXT("the fade order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the fade target is zero"), Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the fade rate is the half-life's"), Output.Flow.RateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(372.0, 0.3)), 1.0e-2f);
		TestFalse(TEXT("the block is off"), Output.bBlockInput);
		TestEqual(TEXT("the input is unblocked"), Ship->GetBlockedInput(), 0);
	});

	It("gate-fades the flow past gate B and refuses to capture in the region", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the flow gate-fades"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);
		TestTrue(TEXT("the gate-fade order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the gate-fade target is zero"), Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the gate-fade deceleration"), Output.Flow.RateMs2, 531.f, 1.0e-2f);
		TestFalse(TEXT("the pull is inactive in the cooldown"), Output.Pull.bActive);

		Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(203000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(300.0, 0.0, 0.0), FVector::ZeroVector, FVector(300.0, 0.0, 0.0)));
		TestEqual(TEXT("still in the cooldown in the gate's field"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestTrue(TEXT("the fade still runs"), Output.Flow.bActive);
		TestFalse(TEXT("no capture while in the region"), Output.Pull.bActive);
	});

	It("absorbs the carries on a hit and recovers down to the limit", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		HitSample.bHit = true;
		FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestFalse(TEXT("the flow order is cleared"), Output.Flow.bActive);
		TestFalse(TEXT("the pull order is cleared"), Output.Pull.bActive);
		TestTrue(TEXT("the hit override is set"), Output.bHitOverride);
		TestEqual(TEXT("the override holds the limit"), Output.HitSpeedMs, 60.f, 1.0e-4f);
		TestEqual(TEXT("the override starts from own 372"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(312.0, 0.3)), 1.0e-2f);
		TestFalse(TEXT("the block is off on the hit"), Output.bBlockInput);
		TestEqual(TEXT("captured by the hit"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("recovering"), Rider->IsRecoveringFromHit());

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the flow carry is cleared"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the pull carry is cleared"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		float SpeedMs = 0.f;
		float OverrideRateMs2 = 0.f;
		TestTrue(TEXT("the ship has the hit override"), Ship->GetSpeedOverride(SpeedMs, OverrideRateMs2));
		TestEqual(TEXT("the ship's override speed"), SpeedMs, 60.f, 1.0e-4f);
		TestEqual(TEXT("the ship's override rate"), OverrideRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(312.0, 0.3)), 1.0e-2f);
		TestEqual(TEXT("the ship is unblocked"), Ship->GetBlockedInput(), 0);

		// The next frame: physics has absorbed the carries; the override rate comes from own 360.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(36000.0, 0.0, 0.0)));
		TestTrue(TEXT("the override keeps running"), Output.bHitOverride);
		TestEqual(TEXT("the override follows own 360"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(300.0, 0.3)), 1.0e-2f);
		TestEqual(TEXT("still captured and locked"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is back while locked"), Output.Pull.bActive);
		TestFalse(TEXT("the flow waits for the unlock"), Output.Flow.bActive);
		TestFalse(TEXT("the block stays off"), Output.bBlockInput);

		// A frame whose sample still carries a pull (off the axis) and a third-party carry: the recovery subtracts the
		// whole total, while the hit frame's formula would subtract Total - Flow - Pull and read another own speed.
		// The pull chases here (the ship is in the corridor, approaching), so these carries only shape the sample.
		const FVector PublishedPullCarryMs(0.0, 30.0, 40.0);
		const FVector PublishedThirdPartyCarryMs(8.0, 20.0, 15.0);
		const FVector PublishedTotalCarryMs = PublishedPullCarryMs + PublishedThirdPartyCarryMs;
		Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(36000.0, 0.0, 0.0)),
			FVector::ZeroVector, PublishedPullCarryMs, PublishedTotalCarryMs));
		const double RecoveryOwnMs = (FVector(360.0, 0.0, 0.0) - PublishedTotalCarryMs).Size();
		TestEqual(TEXT("the recovery subtracts the whole total carry"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(RecoveryOwnMs - 60.0, 0.3)), 1.0e-2f);
		const double HitFrameOwnMs =
			(FVector(360.0, 0.0, 0.0) - (PublishedTotalCarryMs - PublishedPullCarryMs)).Size();
		TestTrue(TEXT("not the hit frame's Total - Flow - Pull"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(HitFrameOwnMs - 60.0, 0.3))) > 1.0f);
		TestTrue(TEXT("not |V| while recovering"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(300.0, 0.3))) > 0.1f);

		// A frame outside the corridor unlocks the re-entry; inside again it rides.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(36000.0, 0.0, 0.0)));
		TestEqual(TEXT("still captured outside the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(36000.0, 0.0, 0.0)));
		TestEqual(TEXT("rides again once unlocked"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow is back"), Output.Flow.bActive);
		TestEqual(TEXT("the flow target is back"), Output.Flow.TargetMs, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestTrue(TEXT("the block is back"), Output.bBlockInput);
	});

	It("starts the hit's own speed from the absorbed carries only", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));

		// Off-axis, non-zero carries: the flow along the axis, the pull (which the hit absorbs too) across it, and a
		// third-party carry that keeps its velocity. Only the third-party share must stay subtracted.
		const FVector FlowCarryMs(372.0, 0.0, 0.0);
		const FVector PullCarryMs(0.0, 30.0, 40.0);
		const FVector ThirdPartyCarryMs(8.0, 20.0, 15.0);
		const FVector TotalCarryMs = FlowCarryMs + PullCarryMs + ThirdPartyCarryMs;
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, PullCarryMs, TotalCarryMs);
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		const double ExpectedOwnMs =
			(FVector(372.0, 0.0, 0.0) - (TotalCarryMs - FlowCarryMs - PullCarryMs)).Size();
		TestEqual(TEXT("own subtracts the third-party carry only, off the axis"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(ExpectedOwnMs - 60.0, 0.3)), 1.0e-2f);
		// The sample discriminates: dropping the pull term, or subtracting the whole total, reads another own speed.
		const double WithoutPullOwnMs =
			(FVector(372.0, 0.0, 0.0) - (TotalCarryMs - FlowCarryMs)).Size();
		const double WholeTotalOwnMs = (FVector(372.0, 0.0, 0.0) - TotalCarryMs).Size();
		TestTrue(TEXT("dropping the pull term changes the own speed"), FMath::Abs(ExpectedOwnMs - WithoutPullOwnMs) > 1.0);
		TestTrue(TEXT("subtracting the whole total changes the own speed"), FMath::Abs(ExpectedOwnMs - WholeTotalOwnMs) > 1.0);
	});

	It("starts the hit's own speed from a bounce's speed", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(-11200.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestEqual(TEXT("own is the bounce's 112 m/s, not 484"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(52.0, 0.3)), 1.0e-2f);
	});

	It("keeps the hit's half-life when another expressway captures the ship", [this]()
	{
		USKKBExpresswayTuning* SlowTuning = MakeTuning();
		USKKBExpresswayTuning* LongTuning = MakeTuning();
		LongTuning->SideExitHalfLifeS = 1.f;
		ASKKBExpressway* First = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), SlowTuning);
		ASKKBExpressway* Second = SpawnExpressway(
			FVector(0.0, 600000.0, 0.0), FVector(0.0, 800000.0, 0.0), LongTuning);
		if (!Rider || !TestNotNull(TEXT("first expressway"), First) || !TestNotNull(TEXT("second expressway"), Second))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		HitSample.bHit = true;
		Step(HitSample);
		TestTrue(TEXT("recovering from the hit on the first"), Rider->IsRecoveringFromHit());

		// Out of the first's region and in the second's gate field, off its corridor: captured by the second.
		const FSKKBExpresswayOutput Output =
			Step(SKKBExpresswayTest::MakeSample(FVector(0.0, 600000.0, 5000.0), FVector(30000.0, 0.0, 0.0)));
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("captured by the second"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the override keeps running"), Output.bHitOverride);
		TestEqual(TEXT("the rate keeps the first's 0.3 s half-life"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(240.0, 0.3)), 1.0e-2f);
		TestTrue(TEXT("not the second's 1 s half-life"),
			Output.HitRateMs2 > static_cast<float>(SKKBExpresswayMath::FadeRateMs2(240.0, 1.0)));
	});

	It("takes a hit from the ship's contact event", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		FFlightContactEvent Contact;
		Ship->OnContact.Broadcast(Contact);
		const FSKKBExpresswayOutput Output =
			Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)));
		TestTrue(TEXT("the contact's hit is absorbed"), Output.bAbsorbedHit);
		TestTrue(TEXT("the contact's hit sets the override"), Output.bHitOverride);
	});

	It("ignores a hit while free with no flow", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Rider->NotifyHit();
		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FVector(-20000.0, 0.0, 0.0)));
		TestFalse(TEXT("NotifyHit outside every region is ignored"), Output.bAbsorbedHit);
		TestFalse(TEXT("no override outside every region"), Output.bHitOverride);
		TestEqual(TEXT("still free"), Rider->GetRide(), ESKKBExpresswayRide::Free);

		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::MakeSample(FVector(-20000.0, 0.0, 0.0));
		HitSample.bHit = true;
		Output = Step(HitSample);
		TestFalse(TEXT("a free sample's hit is ignored"), Output.bAbsorbedHit);
		TestFalse(TEXT("a free sample's hit sets no override"), Output.bHitOverride);
		TestEqual(TEXT("still free after the sample's hit"), Rider->GetRide(), ESKKBExpresswayRide::Free);
	});

	It("runs a leftover pull carry down to zero when the pull stops", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(-3000.0, 0.0, 0.0)));
		TestEqual(TEXT("captured in the cap at rest"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// Clearly moving away from the gate, still in its field, with a leftover pull carry across the axis: the pull
		// stops chasing and the carry runs down at the maximum pull acceleration.
		const FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(-3000.0, 0.0, 0.0), FVector(-6000.0, 0.0, 0.0)),
			FVector::ZeroVector, FVector(0.0, -20.0, 0.0), FVector(0.0, -20.0, 0.0)));
		TestEqual(TEXT("still captured while moving away"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the release order is active"), Output.Pull.bActive);
		TestEqual(TEXT("the release target is zero"), Output.Pull.TargetMs, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the release rate is the max pull acceleration"), Output.Pull.RateMs2, 60.f, 1.0e-3f);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the release order"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestEqual(TEXT("the ship's release target"), Target, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the ship's release rate"), RateMs2, 60.f, 1.0e-3f);
	});

	It("clears every lever on ResetTo and TeleportTo in every state", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const TCHAR* StageNames[] = { TEXT("Captured"), TEXT("Riding"), TEXT("GateCooldown"), TEXT("SideFade"), TEXT("Recovery") };
		for (int32 Stage = 0; Stage < 5; ++Stage)
		{
			for (int32 Relocation = 0; Relocation < 2; ++Relocation)
			{
				TestTrue(*FString::Printf(TEXT("%s: the state is entered"), StageNames[Stage]), EnterResetStage(Stage));
				TestTrue(*FString::Printf(TEXT("%s: the levers are set first"), StageNames[Stage]), ResetStageLeversSet(Stage));
				if (Relocation == 0)
				{
					Ship->ResetTo(FTransform::Identity);
				}
				else
				{
					Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.0, 0.0, 0.0)));
				}
				const FString What = FString::Printf(TEXT("%s after %s"), StageNames[Stage],
					Relocation == 0 ? TEXT("ResetTo") : TEXT("TeleportTo"));
				ExpectCleared(*What);
			}
		}
	});

	It("keeps one owner while two expressways' fields overlap", [this]()
	{
		USKKBExpresswayTuning* FirstTuning = MakeTuning();
		USKKBExpresswayTuning* SecondTuning = MakeTuning();
		SecondTuning->FlowTopSpeedMs = 300.f;
		SecondTuning->FlowAccelMs2 = 200.f;
		SecondTuning->SideExitHalfLifeS = 1.f;
		SecondTuning->MaxPullSpeedMs = 10.f;
		ASKKBExpressway* First = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), FirstTuning);
		ASKKBExpressway* Second = SpawnExpressway(
			FVector(100000.0, 7000.0, 0.0), FVector(100000.0, 207000.0, 0.0), SecondTuning);
		if (!Rider || !TestNotNull(TEXT("first expressway"), First) || !TestNotNull(TEXT("second expressway"), Second))
		{
			return;
		}

		// First capture is unambiguous: at 60 m along, the ship is in the first's field only (the second's gate field
		// starts 400 m away), so no actor-iteration order can decide the owner.
		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FVector(60000.0, 5000.0, 0.0)));
		TestTrue(TEXT("the first expressway owns the ship"), Rider->GetExpressway() == First);
		TestEqual(TEXT("captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);

		// Inside both fields the first keeps the ship, and only its pull acts: the second's MaxPullSpeedMs (10)
		// would aim a different lateral speed.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 5000.0, 0.0)));
		TestTrue(TEXT("the first expressway keeps the ship"), Rider->GetExpressway() == First);
		TestEqual(TEXT("still captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		TestEqual(TEXT("only the first's pull acts"), Output.Pull.TargetMs, FVector(0.0, -30.0, 0.0), 1.0e-3);

		// Ride the first, then leave its corridor for a sideways fade.
		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding the first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 5000.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
		TestEqual(TEXT("sideways fade on the first"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		// Out of the first's region, in the second's field only: the second captures, the fade keeps the first's half-life.
		Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(105000.0, 12000.0, 0.0)),
			FVector(300.0, 0.0, 0.0), FVector::ZeroVector, FVector(300.0, 0.0, 0.0)));
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("captured by the second"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the fade still runs"), Output.Flow.bActive);
		TestEqual(TEXT("the fade keeps the first's half-life"), Output.Flow.RateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(300.0, 0.3)), 1.0e-2f);

		// Into the second's corridor: it rides the second's flow.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 50000.0, 0.0), FVector(0.0, 6000.0, 0.0)));
		TestTrue(TEXT("the second expressway still owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("riding the second"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow is active"), Output.Flow.bActive);
		TestEqual(TEXT("the flow runs along the second's axis"), Output.Flow.TargetMs, FVector(0.0, 300.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the second's flow acceleration"), Output.Flow.RateMs2, 200.f, 1.0e-3f);
	});

	It("ignores an expressway with both gates at one point", [this]()
	{
		// Such an expressway has no corridor and no length; its region would hold the ship with no way out.
		USKKBExpresswayTuning* DegenerateTuning = MakeTuning();
		ASKKBExpressway* Degenerate = SpawnExpressway(
			FVector(1000.0, 2000.0, 0.0), FVector(1000.0, 2000.0, 0.0), DegenerateTuning);
		if (!Rider || !TestNotNull(TEXT("degenerate expressway"), Degenerate))
		{
			return;
		}

		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FVector(1000.0, 2000.0, 0.0)));
		TestEqual(TEXT("the degenerate expressway never owns the ship"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestNull(TEXT("no owner"), Rider->GetExpressway());
		TestFalse(TEXT("no pull order"), Output.Pull.bActive);
		TestFalse(TEXT("no flow order"), Output.Flow.bActive);

		// An owner that becomes degenerate mid-ride loses the ship.
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		Expressway->GateB = Expressway->GateA;
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("a degenerate owner is released"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestNull(TEXT("no owner after the release"), Rider->GetExpressway());
		TestFalse(TEXT("no flow order after the release"), Output.Flow.bActive);
		ExpectCleared(TEXT("degenerate owner"));
	});

	It("clears everything when the owner is destroyed mid-ride", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow lever is set"), ResetStageLeversSet(1));

		Expressway->Destroy();
		const FSKKBExpresswayOutput Output =
			Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestFalse(TEXT("no flow order after the owner dies"), Output.Flow.bActive);
		TestFalse(TEXT("no pull order after the owner dies"), Output.Pull.bActive);
		TestFalse(TEXT("no override after the owner dies"), Output.bHitOverride);
		TestFalse(TEXT("no block after the owner dies"), Output.bBlockInput);
		ExpectCleared(TEXT("destroyed owner"));
	});

	It("clears the flow at once when the gate exit deceleration is zero", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->GateExitDecelMs2 = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		const FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0)));
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the flow is gone at once"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		ExpectNoFlowOrder(TEXT("zero gate deceleration"), Output);
	});

	It("builds the sample from the ship on a real tick", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// A velocity needs a physics body, so the body gets a cube.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("the engine cube"), Cube))
		{
			return;
		}
		UStaticMeshComponent* Body = Ship->GetBody();
		Body->SetStaticMesh(Cube);
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector(36000.0, 0.0, 0.0));
		if (!TestTrue(TEXT("the ship flies 360 m/s"),
			Body->GetPhysicsLinearVelocity().Equals(FVector(36000.0, 0.0, 0.0), 1.0)))
		{
			return;
		}

		Rider->TickComponent(0.016f, LEVELTICK_All, nullptr);
		TestEqual(TEXT("the ship's position rides the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the flow order is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's velocity picks the ride direction"), Target, FVector(372.0, 0.0, 0.0), 1.0e-2);

		// The nose decides the ride direction when the speed is too low to.
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0),
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Rider->TickComponent(0.016f, LEVELTICK_All, nullptr);
		TestEqual(TEXT("still riding at rest"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow order is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's nose picks the ride direction"), Target, FVector(-372.0, 0.0, 0.0), 1.0e-2);

		// The limit comes from the ship's control numbers: 60 m/s without the afterburner.
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector(37200.0, 0.0, 0.0));
		Rider->NotifyHit();
		Rider->TickComponent(0.016f, LEVELTICK_All, nullptr);
		float SpeedMs = 0.f;
		float OverrideRateMs2 = 0.f;
		TestTrue(TEXT("the hit sets the override"), Ship->GetSpeedOverride(SpeedMs, OverrideRateMs2));
		TestEqual(TEXT("the limit is the ship's 60 m/s"), SpeedMs, 60.f, 1.0e-4f);
		TestEqual(TEXT("the rate comes from the ship's 372 m/s"), OverrideRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(312.0, 0.3)), 1.0f);
	});

	It("straightens the nose toward the flow while riding and clears the push otherwise", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// Riding with the nose 20 degrees right of the axis: the flow pushes the stick left, back toward the flow.
		FSKKBExpresswaySample Sample = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		const double TwentyDeg = FMath::DegreesToRadians(20.0);
		Sample.Nose = FVector(FMath::Cos(TwentyDeg), FMath::Sin(TwentyDeg), 0.0);
		FSKKBExpresswayOutput Output = Step(Sample);
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the align order is active"), Output.Align.bActive);
		TestEqual(TEXT("the push turns left toward the flow"), Output.Align.Turn, -0.5f, 1.0e-5f);
		TestEqual(TEXT("level nose and flow: no pitch"), Output.Align.Pitch, 0.f, 1.0e-5f);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the ship has the align bias"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the ship's push turns left"), Turn, -0.5f, 1.0e-5f);
		TestEqual(TEXT("the ship's push has no pitch"), Pitch, 0.f, 1.0e-5f);

		// Captured: the order is inactive and the bias is cleared on the first non-riding frame.
		Output = Step(SKKBExpresswayTest::MakeSample(
			FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestFalse(TEXT("the align order is inactive when captured"), Output.Align.bActive);
		TestFalse(TEXT("the bias is cleared when captured"), Ship->GetSteerBias(Turn, Pitch));

		// The hit transaction leaves the order inactive and clears the bias on its frame.
		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding again"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the bias is back"), Ship->GetSteerBias(Turn, Pitch));
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		HitSample.bHit = true;
		Output = Step(HitSample);
		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestFalse(TEXT("the hit frame leaves the align order inactive"), Output.Align.bActive);
		TestFalse(TEXT("the hit frame clears the bias"), Ship->GetSteerBias(Turn, Pitch));
	});

	It("clears the align bias on a reset and follows the ride direction and AlignAssist", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the bias is set while riding"), Ship->GetSteerBias(Turn, Pitch));
		Ship->ResetTo(FTransform::Identity);
		TestFalse(TEXT("ResetTo clears the bias before the next step"), Ship->GetSteerBias(Turn, Pitch));

		// AlignAssist 0 turns the push off, with no bias left on the ship.
		Tuning->AlignAssist = 0.f;
		FSKKBExpresswayOutput Output =
			Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding with the assist off"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestFalse(TEXT("the align order is inactive at AlignAssist 0"), Output.Align.bActive);
		TestFalse(TEXT("no bias at AlignAssist 0"), Ship->GetSteerBias(Turn, Pitch));

		// Riding toward -X: the push follows Axis x RideSign (-X), so a nose 20 degrees right of the flow is
		// pushed right, toward -X.
		Tuning->AlignAssist = 0.5f;
		FSKKBExpresswaySample Reverse = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 0.0, 0.0), FVector(-6000.0, 0.0, 0.0));
		const double Yaw160Deg = FMath::DegreesToRadians(160.0);
		Reverse.Nose = FVector(FMath::Cos(Yaw160Deg), FMath::Sin(Yaw160Deg), 0.0);
		Output = Step(Reverse);
		TestEqual(TEXT("riding toward -X"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow runs toward -X"), Output.Flow.TargetMs, FVector(-372.0, 0.0, 0.0), 1.0e-3);
		TestTrue(TEXT("the align order is active toward -X"), Output.Align.bActive);
		TestEqual(TEXT("the push turns right from 160 degrees, toward -X"), Output.Align.Turn, 0.5f, 1.0e-5f);
		TestTrue(TEXT("the ship has the -X bias"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the ship's -X bias turn"), Turn, 0.5f, 1.0e-5f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
