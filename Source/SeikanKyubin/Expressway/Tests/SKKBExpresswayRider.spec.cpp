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
		TestFalse(*FString::Printf(TEXT("%s: strafe carry cleared"), What),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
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
				&& Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2)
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
		TestTrue(TEXT("the turn is blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Turn)) != 0);
		TestTrue(TEXT("the pitch is blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Pitch)) != 0);
		TestTrue(TEXT("the throttle is not blocked"),
			(Blocked & static_cast<int32>(EFlightInputMask::Throttle)) == 0);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the flow order"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's flow target"), Target, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the ship's flow rate"), RateMs2, 250.f, 1.0e-3f);
	});

	It("eases the flow out after a side exit", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// The side exit at 10.5 s with a live flow: the ease starts from the carry it had at the exit, at once.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow eases sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestTrue(TEXT("the fade order is active at the exit"), Output.Flow.bActive);
		TestEqual(TEXT("the fade starts at the exit carry"), Output.Flow.TargetMs, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the fade follows its curve"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);

		// One second in the curve is 372 * (1 - 7/27); 1.5 s is half.
		FSKKBExpresswaySample OneSecond = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		OneSecond.TimeS = 11.5;
		Output = Step(OneSecond);
		TestEqual(TEXT("the curve at 1 s"), Output.Flow.TargetMs,
			FVector(372.0 * 20.0 / 27.0, 0.0, 0.0), 1.0e-2);

		FSKKBExpresswaySample HalfWay = OneSecond;
		HalfWay.TimeS = 12.0;
		Output = Step(HalfWay);
		TestEqual(TEXT("the curve at 1.5 s"), Output.Flow.TargetMs, FVector(186.0, 0.0, 0.0), 1.0e-2);

		// At 3 s the curve has reached zero: the order is inactive and the flow forgotten.
		FSKKBExpresswaySample Ended = OneSecond;
		Ended.TimeS = 13.5;
		Output = Step(Ended);
		TestFalse(TEXT("the fade's order is inactive at 3 s"), Output.Flow.bActive);
		TestEqual(TEXT("the flow is forgotten"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the ship's flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the block is off"), Output.bBlockInput);
		TestEqual(TEXT("the input is unblocked"), Ship->GetBlockedInput(), 0);
	});

	It("holds the slide in the exited region, then eases it out", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// The side exit at 10.5 s with a full-stick slide carry: the pull still acts, but the slide is held.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 100.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the slide hold order is active"), Output.Strafe.bActive);
		TestEqual(TEXT("the slide holds its exit carry"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the slide hold does not move it"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// 1 s later the ship is still in the exited expressway's 80 m region: the hold keeps the slide.
		FSKKBExpresswaySample Held = ExitSample;
		Held.TimeS = 11.5;
		Output = Step(Held);
		TestTrue(TEXT("the slide is still held in the region"), Output.Strafe.bActive);
		TestEqual(TEXT("the held slide target"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the held slide rate"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// Out of the region at 11.6 s: the hold ends and the ease starts from the exit carry. Its duration is
		// 1.5 * 100 / 120 = 1.25 s, so it halves after 0.625 s and is spent at 1.25 s.
		FSKKBExpresswaySample Left = ExitSample;
		Left.PositionCm = FVector(100000.0, 9000.0, 0.0);
		Left.TimeS = 11.6;
		Output = Step(Left);
		TestEqual(TEXT("leaving the region releases the ship"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestTrue(TEXT("the slide eases out after the hold"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the ease follows its curve"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = Left;
		HalfEase.TimeS = 12.225;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, FVector(0.0, 50.0, 0.0), 1.0e-2);

		FSKKBExpresswaySample Spent = HalfEase;
		Spent.TimeS = 12.85;
		Output = Step(Spent);
		TestFalse(TEXT("the slide is spent at the end of its ease"), Output.Strafe.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the ship's strafe carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
	});

	It("caps the slide's hold at the fade's duration", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 100.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		ExitSample.TimeS = 10.5;
		Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// 2.9 s in, still inside the region: the hold keeps the slide.
		FSKKBExpresswaySample Held = ExitSample;
		Held.TimeS = 13.4;
		FSKKBExpresswayOutput Output = Step(Held);
		TestTrue(TEXT("the slide is still held at 2.9 s"), Output.Strafe.bActive);
		TestEqual(TEXT("the held slide target"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the held slide rate"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// The fade's duration is also the hold's cap: at 3 s the hold ends even in the region, and the ease starts.
		FSKKBExpresswaySample Capped = ExitSample;
		Capped.TimeS = 13.5;
		Output = Step(Capped);
		TestTrue(TEXT("the slide starts its ease at the cap"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the ease follows its curve"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = Capped;
		HalfEase.TimeS = 14.125;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, FVector(0.0, 50.0, 0.0), 1.0e-2);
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
		LongTuning->HitRecoveryHalfLifeS = 1.f;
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

	It("ignores a hit when no flow or slide is running", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// Captured beside the corridor with only a spent strafe carry (0.4 m/s) and no flow: nothing of the
		// expressway is still carried, so the hit stays the ordinary flight collision.
		FSKKBExpresswaySample Sample = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0));
		Sample.StrafeCarryMs = FVector(0.0, 0.4, 0.0);
		Sample.TotalCarryMs = FVector(0.0, 0.4, 0.0);
		Sample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(Sample);
		TestEqual(TEXT("captured beside the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestFalse(TEXT("the spent slide's hit is ignored"), Output.bAbsorbedHit);
		TestFalse(TEXT("no override for a spent slide"), Output.bHitOverride);
		TestFalse(TEXT("not recovering"), Rider->IsRecoveringFromHit());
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
		FirstTuning->StrafeAccelMs2 = 30.f;
		SecondTuning->StrafeAccelMs2 = 120.f;
		SecondTuning->FlowTopSpeedMs = 300.f;
		SecondTuning->FlowAccelMs2 = 200.f;
		SecondTuning->SideExitFadeS = 1.f;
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

		// Ride the first, then leave its corridor at 10.5 s into a side exit.
		FSKKBExpresswaySample FirstRide =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		FirstRide.TimeS = 10.0;
		Step(FirstRide);
		TestEqual(TEXT("riding the first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FSKKBExpresswaySample FirstExit = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 5000.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 30.0, 0.0));
		FirstExit.StrafeCarryMs = FVector(0.0, 30.0, 0.0);
		FirstExit.TimeS = 10.5;
		Step(FirstExit);
		TestEqual(TEXT("sideways exit on the first"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		// Out of the first's region at 11.5 s, in the second's field only: the second captures, and the fade keeps the
		// first's snapshot through the owner release. The flow is 1 s into the first's 3 s curve (372 * 20/27; the
		// second's 1 s fade would already be over), and leaving the region has ended the slide's hold, so the slide
		// starts its ease from the first's exit carry.
		FSKKBExpresswaySample SecondField = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(105000.0, 12000.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 30.0, 0.0));
		SecondField.StrafeCarryMs = FVector(0.0, 30.0, 0.0);
		SecondField.TimeS = 11.5;
		Output = Step(SecondField);
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("captured by the second"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the fade still runs across the release"), Output.Flow.bActive);
		TestEqual(TEXT("the fade keeps the first's curve"), Output.Flow.TargetMs,
			FVector(372.0 * 20.0 / 27.0, 0.0, 0.0), 1.0e-2);
		TestEqual(TEXT("the fade follows its curve"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);
		TestTrue(TEXT("the slide still eases across the release"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the first's exit slide"), Output.Strafe.TargetMs,
			FVector(0.0, 30.0, 0.0), 1.0e-3);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		// Two seconds in, the fade still keeps the first's numbers, not the second's: 372 * 7/27 from the first's
		// 3 s curve, and the slide's ease uses the first's 30 m/s^2 (1.5 s for 30 m/s; the second's 120 would have
		// ended it already).
		FSKKBExpresswaySample OneSecondLater = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(105000.0, 12000.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 30.0, 0.0));
		OneSecondLater.StrafeCarryMs = FVector(0.0, 30.0, 0.0);
		OneSecondLater.TimeS = 12.5;
		Output = Step(OneSecondLater);
		TestTrue(TEXT("the fade still runs"), Output.Flow.bActive);
		TestEqual(TEXT("the fade keeps the first's curve"), Output.Flow.TargetMs,
			FVector(372.0 * 7.0 / 27.0, 0.0, 0.0), 1.0e-2);
		TestTrue(TEXT("the slide still eases"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease keeps the first's slide acceleration"), Output.Strafe.TargetMs,
			FVector(0.0, 30.0 * 7.0 / 27.0, 0.0), 1.0e-2);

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

	It("slides the ship across the flow with the unblocked stick while riding", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample Sample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		Sample.StickTurn = 0.5f;
		FSKKBExpresswayOutput Output = Step(Sample);
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the strafe order is active"), Output.Strafe.bActive);
		TestEqual(TEXT("half a turn slides right at half the slide speed"), Output.Strafe.TargetMs,
			FVector(0.0, 50.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the slide acceleration"), Output.Strafe.RateMs2, 120.f, 1.0e-3f);
		const int32 Blocked = Ship->GetBlockedInput();
		TestTrue(TEXT("the turn is blocked while riding"),
			(Blocked & static_cast<int32>(EFlightInputMask::Turn)) != 0);
		TestTrue(TEXT("the pitch is blocked while riding"),
			(Blocked & static_cast<int32>(EFlightInputMask::Pitch)) != 0);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the strafe order"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestEqual(TEXT("the ship's strafe target"), Target, FVector(0.0, 50.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the ship's strafe rate"), RateMs2, 120.f, 1.0e-3f);

		// Riding toward -X: right (up x flow) flips to -Y.
		FSKKBExpresswaySample Reverse =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(-6000.0, 0.0, 0.0));
		Reverse.StickTurn = 0.5f;
		Output = Step(Reverse);
		TestEqual(TEXT("riding toward -X"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow runs toward -X"), Output.Flow.TargetMs, FVector(-372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the -X flow's right is -Y"), Output.Strafe.TargetMs, FVector(0.0, -50.0, 0.0), 1.0e-3);
	});

	It("ends the slide after leaving and clears it on a hit and a reset", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.StickTurn = 1.f;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// Off the corridor already outside the 80 m region: the slide's hold ends at once and its ease starts from the
		// exit carry, and the block lifts on the first non-Riding frame.
		FSKKBExpresswaySample Leaving = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 9000.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 20.0, 0.0));
		Leaving.StrafeCarryMs = FVector(0.0, 20.0, 0.0);
		Leaving.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(Leaving);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow eases sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestTrue(TEXT("the slide's ease is ordered"), Output.Strafe.bActive);
		TestEqual(TEXT("it starts from the exit carry"), Output.Strafe.TargetMs, FVector(0.0, 20.0, 0.0), 1.0e-3);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);
		const int32 LeavingBlocked = Ship->GetBlockedInput();
		TestTrue(TEXT("the block no longer silences the turn"),
			(LeavingBlocked & static_cast<int32>(EFlightInputMask::Turn)) == 0);
		TestTrue(TEXT("the block no longer silences the pitch"),
			(LeavingBlocked & static_cast<int32>(EFlightInputMask::Pitch)) == 0);

		// Under half a metre per second the slide is spent: the order is inactive and the carry cleared.
		FSKKBExpresswaySample Spent = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 9000.0, 0.0), FVector(6000.0, 0.0, 0.0));
		Spent.StrafeCarryMs = FVector(0.0, 0.4, 0.0);
		Spent.TotalCarryMs = FVector(372.0, 0.4, 0.0);
		Spent.TimeS = 10.6;
		Output = Step(Spent);
		TestFalse(TEXT("a spent slide is inactive"), Output.Strafe.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the ship's spent strafe carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));

		// Riding again, a reset clears the slide with the rest of the ride.
		Step(RidingSample);
		TestEqual(TEXT("riding again"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the strafe order is back"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		Ship->ResetTo(FTransform::Identity);
		TestFalse(TEXT("ResetTo clears the strafe carry before the next step"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestEqual(TEXT("ResetTo lifts the whole block"), Ship->GetBlockedInput(), 0);

		// A hit absorbs the slide with the flow and the pull: its velocity stays with the body as own, not as a
		// third-party carry the recovery would subtract.
		Step(RidingSample);
		TestEqual(TEXT("riding before the hit"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		const FVector FlowCarryMs(372.0, 0.0, 0.0);
		const FVector StrafeCarryMs(0.0, 30.0, 0.0);
		const FVector ThirdPartyCarryMs(8.0, 20.0, 15.0);
		const FVector TotalCarryMs = FlowCarryMs + StrafeCarryMs + ThirdPartyCarryMs;
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, TotalCarryMs);
		HitSample.StrafeCarryMs = StrafeCarryMs;
		HitSample.bHit = true;
		Output = Step(HitSample);
		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestFalse(TEXT("the hit frame leaves the strafe order inactive"), Output.Strafe.bActive);
		TestFalse(TEXT("the hit clears the ship's strafe carry"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		const double AbsorbedOwnMs = (FVector(372.0, 0.0, 0.0) - ThirdPartyCarryMs).Size();
		TestEqual(TEXT("the hit's own speed absorbs the slide with the flow and pull"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(AbsorbedOwnMs - 60.0, 0.3)), 1.0e-2f);
		const double ThirdPartyOnlyMs =
			(FVector(372.0, 0.0, 0.0) - (StrafeCarryMs + ThirdPartyCarryMs)).Size();
		TestTrue(TEXT("not a third-party carry the recovery subtracts"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(ThirdPartyOnlyMs - 60.0, 0.3))) > 0.1f);
	});

	It("ends the side exit's fade when the ship re-enters the corridor", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 60.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 60.0, 0.0);
		ExitSample.TimeS = 10.5;
		Step(ExitSample);
		TestEqual(TEXT("captured on the side exit"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// Back in the corridor 1 s into the fade: Riding takes over; the flow re-targets and the slide follows
		// the stick again.
		FSKKBExpresswaySample ReentrySample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		ReentrySample.TimeS = 11.5;
		const FSKKBExpresswayOutput Output = Step(ReentrySample);
		TestEqual(TEXT("riding again during the fade"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow is riding again"), Rider->GetFlow(), ESKKBExpresswayFlow::Ride);
		TestTrue(TEXT("the flow order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the flow re-targets along the axis"), Output.Flow.TargetMs, FVector(372.0, 0.0, 0.0), 1.0e-3);
		TestEqual(TEXT("at the flow acceleration"), Output.Flow.RateMs2, 250.f, 1.0e-3f);
		TestTrue(TEXT("the slide follows the centred stick"), Output.Strafe.bActive);
		TestEqual(TEXT("the slide's stick target"), Output.Strafe.TargetMs, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the slide acceleration"), Output.Strafe.RateMs2, 120.f, 1.0e-3f);
	});

	It("absorbs a hit during the side exit's fade", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 60.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 60.0, 0.0);
		ExitSample.TimeS = 10.5;
		Step(ExitSample);
		TestEqual(TEXT("captured on the side exit"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// A hit 1 s into the fade absorbs the easing flow and held slide with the rest.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 60.0, 0.0));
		HitSample.StrafeCarryMs = FVector(0.0, 60.0, 0.0);
		HitSample.TimeS = 11.5;
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);
		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestTrue(TEXT("the hit override is set"), Output.bHitOverride);
		TestFalse(TEXT("the flow order is cleared"), Output.Flow.bActive);
		TestFalse(TEXT("the slide order is cleared"), Output.Strafe.bActive);
		TestEqual(TEXT("the flow is gone"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the slide carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
	});

	It("absorbs a hit during the slide's hold after the flow ended", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// A side exit whose flow is already spent (<= 0.5 m/s): Flow is None at once, but the slide still holds.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(0.4, 0.0, 0.0), FVector::ZeroVector, FVector(0.4, 100.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("the flow is spent at the exit"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("no flow order"), Output.Flow.bActive);
		TestTrue(TEXT("the slide still holds"), Output.Strafe.bActive);
		TestEqual(TEXT("the hold keeps the slide"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("the hold does not move it"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// A hit 1 s later, still in the region and the slide's hold: the slide is absorbed with everything else.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(0.4, 0.0, 0.0), FVector::ZeroVector, FVector(0.4, 100.0, 0.0));
		HitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		HitSample.TimeS = 11.5;
		HitSample.bHit = true;
		Output = Step(HitSample);
		TestTrue(TEXT("the slide-only hit is absorbed"), Output.bAbsorbedHit);
		TestTrue(TEXT("the hit override is set"), Output.bHitOverride);
		TestTrue(TEXT("recovering"), Rider->IsRecoveringFromHit());
		TestFalse(TEXT("the flow order is cleared"), Output.Flow.bActive);
		TestFalse(TEXT("the slide order is cleared"), Output.Strafe.bActive);
		TestEqual(TEXT("the flow is gone"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the slide carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		// The own speed absorbs the slide share: |(372,0,0)|, not |(372,0,0) - (0,100,0)|.
		const double OwnMs = 372.0;
		TestEqual(TEXT("the own speed absorbs the slide"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - 60.0, 0.3)), 1.0e-2f);
		const double SlideAsThirdPartyMs = (FVector(372.0, 0.0, 0.0) - FVector(0.0, 100.0, 0.0)).Size();
		TestTrue(TEXT("not the slide as a third-party carry"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(SlideAsThirdPartyMs - 60.0, 0.3))) > 0.1f);
	});

	It("absorbs a hit during the slide's ease and keeps the exiting expressway's half-life", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->SideExitFadeS = 0.f;
		Tuning->HitRecoveryHalfLifeS = 0.5f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// Outside the region with a zero fade: the flow is absorbed at the exit frame and the slide starts its ease;
		// the owner is released on the next frame, so a hit's half-life must come from the side-exit snapshot (R9).
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 9000.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 100.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestFalse(TEXT("the flow is absorbed at once"), Output.Flow.bActive);
		TestTrue(TEXT("the slide eases"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs,
			FVector(0.0, 100.0, 0.0), 1.0e-3);

		// A hit 0.3 s into the ease (D = 1.5 * 100 / 120 = 1.25 s), already outside the region: absorbed, with the
		// exiting expressway's recorded 0.5 s half-life, not the class default's 0.3.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 9000.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector::ZeroVector, FVector::ZeroVector, FVector(0.0, 100.0, 0.0));
		HitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		HitSample.TimeS = 10.8;
		HitSample.bHit = true;
		Output = Step(HitSample);
		TestEqual(TEXT("free after the owner release"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestTrue(TEXT("the hit during the ease is absorbed"), Output.bAbsorbedHit);
		TestTrue(TEXT("the hit override is set"), Output.bHitOverride);
		TestTrue(TEXT("recovering"), Rider->IsRecoveringFromHit());
		TestFalse(TEXT("the flow order stays inactive"), Output.Flow.bActive);
		TestFalse(TEXT("the slide order is cleared"), Output.Strafe.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the slide carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		const double OwnMs = 372.0;
		TestEqual(TEXT("the own speed absorbs the slide"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - 60.0, 0.5)), 1.0e-2f);
		TestTrue(TEXT("not the class default half-life"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - 60.0, 0.3))) > 0.1f);
	});

	It("absorbs the flow at once when the side exit's fade is zero", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->SideExitFadeS = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// No fade: the flow is absorbed at the exit frame (it stays with the body), and the slide still eases from
		// the exit carry over 1.5 * 100 / 120 = 1.25 s.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, OutsideCorridorCm(), 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 100.0, 0.0));
		ExitSample.StrafeCarryMs = FVector(0.0, 100.0, 0.0);
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow is gone at once"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("no flow order is set"), Output.Flow.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the ship's flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestTrue(TEXT("the slide still eases"), Output.Strafe.bActive);
		TestEqual(TEXT("from the exit carry"), Output.Strafe.TargetMs, FVector(0.0, 100.0, 0.0), 1.0e-3);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = ExitSample;
		HalfEase.TimeS = 11.125;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, FVector(0.0, 50.0, 0.0), 1.0e-2);

		FSKKBExpresswaySample Spent = ExitSample;
		Spent.TimeS = 11.75;
		Output = Step(Spent);
		TestFalse(TEXT("the slide is spent at the end of its ease"), Output.Strafe.bActive);
	});

	It("keeps the gate exit's constant brake and no side fade", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample GateSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FVector(372.0, 0.0, 0.0), FVector::ZeroVector, FVector(372.0, 0.0, 0.0));
		GateSample.TimeS = 10.5;
		const FSKKBExpresswayOutput Output = Step(GateSample);
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the gate fade"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);
		TestTrue(TEXT("the gate fade order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the gate fade targets zero"), Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3);
		TestEqual(TEXT("the gate fade deceleration"), Output.Flow.RateMs2, 531.f, 1.0e-2f);
		TestFalse(TEXT("the slide is not held"), Output.Strafe.bActive);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
