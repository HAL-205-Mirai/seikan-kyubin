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
#include "FlightCarry.h"
#include "FlightControlMath.h"
#include "FlightInput.h"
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
	ASKKBExpressway* SpawnExpressway(const FVector& GateACm, const FVector& GateBCm, USKKBExpresswayTuning* Tuning,
		TFunction<void(ASKKBExpressway&)> Configure = nullptr)
	{
		return SKKBExpresswayTest::SpawnExpressway(World, GateACm, GateBCm, Tuning, Configure);
	}

	/** The feel table this spec's tunings were built from (SKKBExpresswayTestWorld.h); no case reads a C++ default. */
	static const SKKBExpresswayTest::FExpresswayTestFeel& Feel()
	{
		return SKKBExpresswayTest::FeelDefaults();
	}
	/** A world point at the actor's tube middle, SideCm across it in the slide's Right direction. */
	static FVector BesideTubePointCm(const ASKKBExpressway* Expressway, double SideCm)
	{
		if (!Expressway)
		{
			return FVector::ZeroVector;
		}
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		FVector Up;
		FVector Right;
		SKKBExpresswayMath::SlideFrame(SegmentCm.GetSafeNormal(), Up, Right);
		return Shape.GateACm + SegmentCm * 0.5 + Right * SideCm;
	}

	/** A point a metre outside the actor's tube wall, at its middle: out of the corridor, inside its field. */
	static FVector OutsideCorridorPointCm(const ASKKBExpressway* Expressway)
	{
		return Expressway ? BesideTubePointCm(Expressway, Expressway->GetShape().TubeRadiusCm + 1000.0)
			: FVector::ZeroVector;
	}

	/** A point ten metres outside the actor's tube field, at its middle: out of its region. */
	static FVector OutsideRegionPointCm(const ASKKBExpressway* Expressway)
	{
		return Expressway ? BesideTubePointCm(Expressway, Expressway->GetShape().TubeFieldRadiusCm + 1000.0)
			: FVector::ZeroVector;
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
	bool EnterResetStage(int32 Stage, const ASKKBExpressway* Expressway)
	{
		Rider->ResetRide();
		const double FlowTopMs = Expressway ? static_cast<double>(Expressway->GetTuning().FlowTopSpeedMs) : 0.0;
		if (Stage == 0)
		{
			Rider->StepRide(SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway)));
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
				FVector(FlowTopMs, 0.0, 0.0), FVector::ZeroVector, FVector(FlowTopMs, 0.0, 0.0)));
			return Rider->GetRide() == ESKKBExpresswayRide::GateCooldown;
		}
		if (Stage == 3)
		{
			Rider->StepRide(SKKBExpresswayTest::WithCarries(
				SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
				FVector(FlowTopMs, 0.0, 0.0), FVector::ZeroVector, FVector(FlowTopMs, 0.0, 0.0)));
			return Rider->GetFlow() == ESKKBExpresswayFlow::SideFade;
		}
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FVector(FlowTopMs, 0.0, 0.0), FVector::ZeroVector, FVector(FlowTopMs, 0.0, 0.0));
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
			Step(SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway)));
		TestEqual(TEXT("captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the expressway owns the ship"), Rider->GetExpressway() == Expressway);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		const FVector CapPullMs(0.0, -static_cast<double>(Tuning->MaxPullSpeedMs), 0.0);
		TestEqual(TEXT("the pull aims at the axis"), Output.Pull.TargetMs, CapPullMs, 1.0e-3f);
		TestTrue(TEXT("the pull has a rate"), Output.Pull.RateMs2 > 0.f);
		ExpectNoFlowOrder(TEXT("beside the corridor"), Output);
		TestEqual(TEXT("no flow state"), Rider->GetFlow(), ESKKBExpresswayFlow::None);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the pull order"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestEqual(TEXT("the ship's pull target"), Target, CapPullMs, 1.0e-3f);
	});

	It("sucks a ship at rest in front of gate A through the gate", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		// This case's own gate and field shape, not the class defaults (those are pinned by ShapeDefaults): the two
		// samples below are derived from the actor's 45 m gate field, so a change of the C++ shape defaults cannot
		// move them outside it.
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning,
			[](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 20.f;
				Actor.GateFieldRadiusM = 45.f;
				Actor.FunnelLengthM = 0.f;
				Actor.TubeRadiusM = 25.f;
				Actor.TubeFieldRadiusM = 60.f;
			});
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// Half the gate field in front of gate A: in its cap, outside the corridor.
		const double InTheFieldCm = -0.5 * Expressway->GetShape().GateFieldRadiusCm;
		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FVector(InTheFieldCm, 0.0, 0.0)));
		TestEqual(TEXT("captured in the gate's field"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		const FVector CapPullMs(static_cast<double>(Tuning->MaxPullSpeedMs), 0.0, 0.0);
		TestEqual(TEXT("the pull draws the ship to gate A"), Output.Pull.TargetMs, CapPullMs, 1.0e-3f);
		TestTrue(TEXT("the pull has a rate"), Output.Pull.RateMs2 > 0.f);

		// One metre in front of the gate: still inside the field, and the pull still aims through it.
		const double AtTheGateCm = -100.0;
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(AtTheGateCm, 0.0, 0.0)));
		TestEqual(TEXT("still captured at the gate"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is still active"), Output.Pull.bActive);
		TestEqual(TEXT("the pull still draws it through the gate"), Output.Pull.TargetMs, CapPullMs, 1.0e-3f);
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
		const FVector FlowTargetMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		TestEqual(TEXT("the flow target"), Output.Flow.TargetMs, FlowTargetMs, 1.0e-3f);
		TestEqual(TEXT("the flow acceleration"), Output.Flow.RateMs2, Tuning->FlowAccelMs2, 1.0e-3f);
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
		TestEqual(TEXT("the ship's flow target"), Target, FlowTargetMs, 1.0e-3f);
		TestEqual(TEXT("the ship's flow rate"), RateMs2, Tuning->FlowAccelMs2, 1.0e-3f);
	});

	It("eases the flow out after a side exit", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);
		const double ExitTimeS = 10.5;
		const double FadeDurationS = static_cast<double>(Tuning->SideExitFadeS);

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = ExitTimeS - 0.5;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// The side exit at 10.5 s with a live flow: the ease starts from the carry it had at the exit, at once.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		ExitSample.TimeS = ExitTimeS;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow eases sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestTrue(TEXT("the fade order is active at the exit"), Output.Flow.bActive);
		TestEqual(TEXT("the fade starts at the exit carry"), Output.Flow.TargetMs, FlowCarryMs, 1.0e-3f);
		TestEqual(TEXT("the fade follows its curve"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);

		// One second in the curve is V0 * (1 - 7/27); 1.5 s is half.
		FSKKBExpresswaySample OneSecond = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		OneSecond.TimeS = ExitTimeS + FadeDurationS / 3.0;
		Output = Step(OneSecond);
		TestEqual(TEXT("the curve at a third of the fade"), Output.Flow.TargetMs,
			FVector(FlowTopMs * 20.0 / 27.0, 0.0, 0.0), 1.0e-2f);

		FSKKBExpresswaySample HalfWay = OneSecond;
		HalfWay.TimeS = ExitTimeS + FadeDurationS * 0.5;
		Output = Step(HalfWay);
		TestEqual(TEXT("the curve halfway through"), Output.Flow.TargetMs, FVector(FlowTopMs * 0.5, 0.0, 0.0), 1.0e-2f);

		// The curve's end is not the carry's end: a frame that jumps past the fade while the physics still carries
		// the flow keeps publishing a zero target at the follow rate, so the rest of the carry is eased out instead
		// of being handed to the ship's own speed.
		FSKKBExpresswaySample Ended = OneSecond;
		Ended.TimeS = ExitTimeS + FadeDurationS + 0.5;
		Output = Step(Ended);
		TestTrue(TEXT("the order keeps easing past the curve's end"), Output.Flow.bActive);
		TestEqual(TEXT("past the end the target is zero"), Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the tail follows at the fade rate"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);
		TestEqual(TEXT("the flow is still fading"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship still has the flow order"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's tail target"), Target, FVector::ZeroVector, 1.0e-3f);

		// Only once the carry the same snapshot published is spent does the flow clear.
		FSKKBExpresswaySample Spent = Ended;
		Spent.FlowCarryMs = FVector(0.4, 0.0, 0.0);
		Spent.TotalCarryMs = FVector(0.4, 0.0, 0.0);
		Spent.TimeS = ExitTimeS + FadeDurationS + 0.6;
		Output = Step(Spent);
		TestFalse(TEXT("a spent carry ends the fade"), Output.Flow.bActive);
		TestEqual(TEXT("the flow is forgotten"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("the ship's flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the block is off"), Output.bBlockInput);
		TestEqual(TEXT("the input is unblocked"), Ship->GetBlockedInput(), 0);
	});

	It("keeps a fade shorter than one game step easing inside the carry step", [this]()
	{
		// The fade's clock runs out before a single 60 Hz frame is over, so the curve never publishes a target the
		// physics could follow: the rider must keep publishing the zero target until the carry the same snapshot
		// reports is spent, and the carry step must take it to zero (own speed never jumps).
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->SideExitFadeS = 0.01f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const double Dt = 1.0 / 60.0;
		const double ExitTimeS = 10.5;
		const FVector OwnMs(50.0, 0.0, 0.0);
		const FVector FlowTopMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);

		// The physics the ship would run: one carried state stepped by FlightCarry::Fly with the output's command.
		TArray<FFlightCarryState> States;
		FFlightCarryState FlowState;
		FlowState.Reason = SKKBShipReasons::ExpresswayFlow;
		FlowState.Serial = 7;
		FlowState.VelocityMs = FlowTopMs;
		States.Add(FlowState);

		auto CommandsOf = [](const FSKKBExpresswayOutput& Output)
		{
			TArray<FFlightCarryCommand> Commands;
			if (Output.Flow.bActive)
			{
				FFlightCarryCommand Command;
				Command.Reason = SKKBShipReasons::ExpresswayFlow;
				Command.Serial = 7;
				Command.TargetMs = Output.Flow.TargetMs;
				Command.RateMs2 = Output.Flow.RateMs2;
				Commands.Add(Command);
			}
			return Commands;
		};
		auto FlyFrame = [&States, &CommandsOf, &Dt](const FSKKBExpresswayOutput& Output, const FVector& BodyMs)
		{
			const TArray<FFlightCarryCommand> Commands = CommandsOf(Output);
			// Own speed flies itself unchanged here: this test checks that the carries never hand it a jump.
			return FlightCarry::Fly(States, Commands, BodyMs, [](const FVector& OwnMs) { return OwnMs; },
				static_cast<float>(Dt));
		};

		FVector BodyMs = OwnMs + FlowTopMs;
		double TimeS = ExitTimeS - 0.5;
		auto StepOneFrame = [this, &Dt, &TimeS, &BodyMs, &States](const FVector& PositionCm)
		{
			TimeS += Dt;
			FSKKBExpresswaySample Sample =
				SKKBExpresswayTest::MakeSample(PositionCm, BodyMs * 100.0);
			Sample.TimeS = TimeS;
			Sample.FlowCarryMs = FlightCarry::Sum(States);
			Sample.TotalCarryMs = Sample.FlowCarryMs;
			return Step(Sample);
		};

		FSKKBExpresswayOutput Output = StepOneFrame(FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		BodyMs = FlyFrame(Output, BodyMs);

		// The side exit at 10.5 s publishes the exit carry as the faded curve's first target.
		TimeS = ExitTimeS - Dt;
		Output = StepOneFrame(OutsideCorridorPointCm(Expressway));
		TestEqual(TEXT("the flow eases sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestEqual(TEXT("the exit target is the exit carry"), Output.Flow.TargetMs, FlowTopMs, 1.0e-3f);
		BodyMs = FlyFrame(Output, BodyMs);
		TestEqual(TEXT("the exit does not change own speed"), BodyMs - FlightCarry::Sum(States), OwnMs, 1.0e-3f);

		// From the next frame the curve's clock is already over. The flow carries the top speed the physics holds;
		// the order must keep easing it at the follow rate until that carry is spent.
		bool bSawTail = false;
		double PreviousCarryMs = FlightCarry::Sum(States).Size();
		for (int32 Frame = 0; Frame < 8 && Rider->GetFlow() != ESKKBExpresswayFlow::None; ++Frame)
		{
			Output = StepOneFrame(OutsideCorridorPointCm(Expressway));
			if (FlightCarry::Sum(States).Size() > 0.5)
			{
				TestTrue(*FString::Printf(TEXT("frame %d: the tail order is active"), Frame), Output.Flow.bActive);
				TestEqual(*FString::Printf(TEXT("frame %d: the tail targets zero"), Frame),
					Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3f);
				TestEqual(*FString::Printf(TEXT("frame %d: the flow is still fading"), Frame),
					Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
			}
			BodyMs = FlyFrame(Output, BodyMs);
			TestEqual(*FString::Printf(TEXT("frame %d: own speed does not jump"), Frame),
				BodyMs - FlightCarry::Sum(States), OwnMs, 0.51f);
			const double CarryMs = FlightCarry::Sum(States).Size();
			TestTrue(*FString::Printf(TEXT("frame %d: the carry keeps falling"), Frame),
				CarryMs <= PreviousCarryMs + 1.0e-6);
			PreviousCarryMs = CarryMs;
			bSawTail = bSawTail || Output.Flow.bActive;
		}
		TestTrue(TEXT("the tail ran past the curve's end"), bSawTail);
		TestEqual(TEXT("the spent carry clears the flow"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestTrue(TEXT("the carry reached zero"), FlightCarry::Sum(States).Size() <= 0.5);
		TestEqual(TEXT("the whole fade kept own speed"), BodyMs - FlightCarry::Sum(States), OwnMs, 0.51f);
	});

	It("holds the slide in the exited region, then eases it out", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const double SlideMs = static_cast<double>(Tuning->StrafeSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);
		const FVector SlideCarryMs(0.0, SlideMs, 0.0);
		const double EaseDurationS = 1.5 * SlideMs / static_cast<double>(Tuning->StrafeAccelMs2);
		const double ExitTimeS = 10.5;

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = ExitTimeS - 0.5;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// The side exit at 10.5 s with a full-stick slide carry: the pull still acts, but the slide is held.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = ExitTimeS;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the slide hold order is active"), Output.Strafe.bActive);
		TestEqual(TEXT("the slide holds its exit carry"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the slide hold does not move it"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// 1 s later the ship is still in the exited expressway's 80 m region: the hold keeps the slide.
		FSKKBExpresswaySample Held = ExitSample;
		Held.TimeS = ExitTimeS + 1.0;
		Output = Step(Held);
		TestTrue(TEXT("the slide is still held in the region"), Output.Strafe.bActive);
		TestEqual(TEXT("the held slide target"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the held slide rate"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// Out of the region at 11.6 s: the hold ends and the ease starts from the exit carry. Its duration makes the
		// smoothstep's peak deceleration the exiting expressway's slide acceleration.
		FSKKBExpresswaySample Left = ExitSample;
		Left.PositionCm = OutsideRegionPointCm(Expressway);
		Left.TimeS = ExitTimeS + 1.1;
		Output = Step(Left);
		TestEqual(TEXT("leaving the region releases the ship"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestTrue(TEXT("the slide eases out after the hold"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the ease follows its curve"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = Left;
		HalfEase.TimeS = Left.TimeS + EaseDurationS * 0.5;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, SlideCarryMs * 0.5, 1.0e-2f);

		// The ease's clock ending is not its carry's end: a frame that jumps past it while the slide is still
		// carried keeps the zero target at the follow rate, then a spent carry ends the side exit.
		FSKKBExpresswaySample Ended = Left;
		Ended.TimeS = Left.TimeS + EaseDurationS + 0.5;
		Output = Step(Ended);
		TestTrue(TEXT("the slide keeps easing past the ease's end"), Output.Strafe.bActive);
		TestEqual(TEXT("past the end the target is zero"), Output.Strafe.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the tail follows at the fade rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample Spent = Ended;
		Spent.StrafeCarryMs = FVector(0.0, 0.4, 0.0);
		Spent.TotalCarryMs = FlowCarryMs + Spent.StrafeCarryMs;
		Spent.TimeS = Ended.TimeS + 0.1;
		Output = Step(Spent);
		TestFalse(TEXT("a spent slide ends the ease"), Output.Strafe.bActive);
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

		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const double SlideMs = static_cast<double>(Tuning->StrafeSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);
		const FVector SlideCarryMs(0.0, SlideMs, 0.0);
		const double EaseDurationS = 1.5 * SlideMs / static_cast<double>(Tuning->StrafeAccelMs2);
		const double ExitTimeS = 10.5;
		const double HoldCapS = static_cast<double>(Tuning->SideExitFadeS);

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = ExitTimeS - 0.5;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = ExitTimeS;
		Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// Just before the cap, still inside the region: the hold keeps the slide.
		FSKKBExpresswaySample Held = ExitSample;
		Held.TimeS = ExitTimeS + HoldCapS - 0.1;
		FSKKBExpresswayOutput Output = Step(Held);
		TestTrue(TEXT("the slide is still held before the cap"), Output.Strafe.bActive);
		TestEqual(TEXT("the held slide target"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the held slide rate"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// The fade's duration is also the hold's cap: at the cap the hold ends even in the region, and the ease starts.
		FSKKBExpresswaySample Capped = ExitSample;
		Capped.TimeS = ExitTimeS + HoldCapS;
		Output = Step(Capped);
		TestTrue(TEXT("the slide starts its ease at the cap"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the ease follows its curve"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = Capped;
		HalfEase.TimeS = ExitTimeS + HoldCapS + EaseDurationS * 0.5;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, SlideCarryMs * 0.5, 1.0e-2f);
	});

	It("eases the flow out past gate B like a side exit and refuses to capture in the region", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);
		const double ExitTimeS = 10.5;
		const double FadeDurationS = static_cast<double>(Tuning->GateExitFadeS);

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = ExitTimeS - 0.5;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// The gate exit starts the ease at the flow the ship had: no step down at the gate.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		ExitSample.TimeS = ExitTimeS;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the flow gate-fades"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);
		TestTrue(TEXT("the gate-fade order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Flow.TargetMs, FlowCarryMs, 1.0e-3f);
		TestEqual(TEXT("the ease follows its curve"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);
		TestFalse(TEXT("the pull is inactive in the cooldown"), Output.Pull.bActive);

		// The same smoothstep as the side exit: a third in is V0 * (1 - 7/27), halfway is half.
		FSKKBExpresswaySample Later = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(203000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		Later.TimeS = ExitTimeS + FadeDurationS / 3.0;
		Output = Step(Later);
		TestEqual(TEXT("still in the cooldown in the gate's field"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the curve at a third of the fade"), Output.Flow.TargetMs,
			FVector(FlowTopMs * 20.0 / 27.0, 0.0, 0.0), 1.0e-2f);
		TestFalse(TEXT("no capture while in the region"), Output.Pull.bActive);

		Later.TimeS = ExitTimeS + FadeDurationS * 0.5;
		Output = Step(Later);
		TestEqual(TEXT("the curve halfway through"), Output.Flow.TargetMs, FVector(FlowTopMs * 0.5, 0.0, 0.0), 1.0e-2f);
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

		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const double HalfLifeS = static_cast<double>(Tuning->HitRecoveryHalfLifeS);
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		HitSample.bHit = true;
		FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestFalse(TEXT("the flow order is cleared"), Output.Flow.bActive);
		TestFalse(TEXT("the pull order is cleared"), Output.Pull.bActive);
		TestTrue(TEXT("the hit override is set"), Output.bHitOverride);
		TestEqual(TEXT("the override holds the limit"), Output.HitSpeedMs, static_cast<float>(HitSample.LimitMs), 1.0e-4f);
		TestEqual(TEXT("the override starts from own 372"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(372.0 - HitSample.LimitMs, HalfLifeS)), 1.0e-2f);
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
		TestEqual(TEXT("the ship's override speed"), SpeedMs, static_cast<float>(HitSample.LimitMs), 1.0e-4f);
		TestEqual(TEXT("the ship's override rate"), OverrideRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(372.0 - HitSample.LimitMs, HalfLifeS)), 1.0e-2f);
		TestEqual(TEXT("the ship is unblocked"), Ship->GetBlockedInput(), 0);

		// The next frame: physics has absorbed the carries; the override rate comes from own 360.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(36000.0, 0.0, 0.0)));
		TestTrue(TEXT("the override keeps running"), Output.bHitOverride);
		TestEqual(TEXT("the override follows own 360"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(360.0 - HitSample.LimitMs, HalfLifeS)), 1.0e-2f);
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
		const FVector RecoveryVelocityMs(360.0, 0.0, 0.0);
		const double RecoveryOwnMs = (RecoveryVelocityMs - PublishedTotalCarryMs).Size();
		TestEqual(TEXT("the recovery subtracts the whole total carry"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(RecoveryOwnMs - HitSample.LimitMs, HalfLifeS)), 1.0e-2f);
		const double HitFrameOwnMs =
			(RecoveryVelocityMs - (PublishedTotalCarryMs - PublishedPullCarryMs)).Size();
		TestTrue(TEXT("not the hit frame's Total - Flow - Pull"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(HitFrameOwnMs - HitSample.LimitMs, HalfLifeS))) > 1.0f);
		TestTrue(TEXT("not |V| while recovering"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(
				RecoveryVelocityMs.Size() - HitSample.LimitMs, HalfLifeS))) > 0.1f);

		// A frame outside the corridor unlocks the re-entry; inside again it rides.
		Output = Step(SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(36000.0, 0.0, 0.0)));
		TestEqual(TEXT("still captured outside the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(36000.0, 0.0, 0.0)));
		TestEqual(TEXT("rides again once unlocked"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow is back"), Output.Flow.bActive);
		TestEqual(TEXT("the flow target is back"), Output.Flow.TargetMs, FlowCarryMs, 1.0e-3f);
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
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FVector PullCarryMs(0.0, 30.0, 40.0);
		const FVector ThirdPartyCarryMs(8.0, 20.0, 15.0);
		const FVector TotalCarryMs = FlowCarryMs + PullCarryMs + ThirdPartyCarryMs;
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, PullCarryMs, TotalCarryMs);
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		const FVector VelocityMs(372.0, 0.0, 0.0);
		const double ExpectedOwnMs = (VelocityMs - (TotalCarryMs - FlowCarryMs - PullCarryMs)).Size();
		TestEqual(TEXT("own subtracts the third-party carry only, off the axis"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(ExpectedOwnMs - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS)), 1.0e-2f);
		// The sample discriminates: dropping the pull term, or subtracting the whole total, reads another own speed.
		const double WithoutPullOwnMs =
			(VelocityMs - (TotalCarryMs - FlowCarryMs)).Size();
		const double WholeTotalOwnMs = (VelocityMs - TotalCarryMs).Size();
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
			FVector(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), FVector::ZeroVector,
			FVector(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0));
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);

		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestEqual(TEXT("own is the bounce's 112 m/s, not 484"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(112.0 - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS)), 1.0e-2f);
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
		const FVector FlowCarryMs(static_cast<double>(SlowTuning->FlowTopSpeedMs), 0.0, 0.0);
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		HitSample.bHit = true;
		Step(HitSample);
		TestTrue(TEXT("recovering from the hit on the first"), Rider->IsRecoveringFromHit());

		// Out of the first's region and in the second's gate field, off its corridor: captured by the second.
		const FSKKBExpresswaySample SecondFieldSample =
			SKKBExpresswayTest::MakeSample(FVector(0.0, 600000.0, 5000.0), FVector(30000.0, 0.0, 0.0));
		const FSKKBExpresswayOutput Output = Step(SecondFieldSample);
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("captured by the second"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the override keeps running"), Output.bHitOverride);
		const double OwnMs = (SecondFieldSample.VelocityCmS * 0.01).Size();
		TestEqual(TEXT("the rate keeps the first's half-life"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - SecondFieldSample.LimitMs,
				SlowTuning->HitRecoveryHalfLifeS)), 1.0e-2f);
		TestTrue(TEXT("not the second's longer half-life"),
			Output.HitRateMs2 > static_cast<float>(SKKBExpresswayMath::FadeRateMs2(
				OwnMs - SecondFieldSample.LimitMs, LongTuning->HitRecoveryHalfLifeS)));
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
			OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0));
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
		TestEqual(TEXT("the release target is zero"), Output.Pull.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the release rate is the max pull acceleration"), Output.Pull.RateMs2,
			Tuning->MaxPullAccelMs2, 1.0e-3f);

		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the release order"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestEqual(TEXT("the ship's release target"), Target, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the ship's release rate"), RateMs2, Tuning->MaxPullAccelMs2, 1.0e-3f);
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
				TestTrue(*FString::Printf(TEXT("%s: the state is entered"), StageNames[Stage]), EnterResetStage(Stage, Expressway));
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
		// This test's own shapes, not the class defaults (those are pinned by ShapeDefaults): the first's tube is 35 m
		// in a 90 m field, the second's gate field is 85 m. Every sample below is derived from them.
		auto ConfigureFirst = [](ASKKBExpressway& Actor)
		{
			Actor.GateRadiusM = 25.f;
			Actor.GateFieldRadiusM = 70.f;
			Actor.FunnelLengthM = 0.f;
			Actor.TubeRadiusM = 35.f;
			Actor.TubeFieldRadiusM = 90.f;
		};
		auto ConfigureSecond = [](ASKKBExpressway& Actor)
		{
			Actor.GateRadiusM = 20.f;
			Actor.GateFieldRadiusM = 85.f;
			Actor.FunnelLengthM = 0.f;
			Actor.TubeRadiusM = 25.f;
			Actor.TubeFieldRadiusM = 75.f;
		};
		ASKKBExpressway* First = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), FirstTuning,
			ConfigureFirst);
		ASKKBExpressway* Second = SpawnExpressway(
			FVector(100000.0, 7000.0, 0.0), FVector(100000.0, 207000.0, 0.0), SecondTuning, ConfigureSecond);
		if (!Rider || !TestNotNull(TEXT("first expressway"), First) || !TestNotNull(TEXT("second expressway"), Second))
		{
			return;
		}

		const SKKBExpresswayMath::FShape FirstShape = First->GetShape();
		const SKKBExpresswayMath::FShape SecondShape = Second->GetShape();
		const FVector FirstFlowCarryMs(static_cast<double>(FirstTuning->FlowTopSpeedMs), 0.0, 0.0);
		// The test's full-stick slide carry; the first's 30 m/s^2 slide acceleration eases it over 1.5 s.
		const FVector FirstSlideCarryMs(0.0, 30.0, 0.0);
		const double FadeDurationS = static_cast<double>(FirstTuning->SideExitFadeS);
		const double ExitTimeS = 10.5;
		// 15 m outside the first's 35 m wall: out of its corridor, inside its 90 m field.
		const double OffAxisY = FirstShape.TubeRadiusCm + 1500.0;

		// First capture is unambiguous: at 60 m along, the ship is in the first's field only (the second's gate field
		// starts 400 m away), so no actor-iteration order can decide the owner.
		const FVector FirstBesideCm(60000.0, OffAxisY, 0.0);
		FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::MakeSample(FirstBesideCm));
		TestFalse(TEXT("the first capture point is outside the first's corridor"),
			SKKBExpresswayMath::Probe(FirstShape, FirstBesideCm).bInCorridor);
		TestTrue(TEXT("the first capture point is in the first's field"),
			SKKBExpresswayMath::Probe(FirstShape, FirstBesideCm).bInField);
		TestFalse(TEXT("the first capture point is outside the second's region"),
			SKKBExpresswayMath::Probe(SecondShape, FirstBesideCm).bInRegion);
		TestTrue(TEXT("the first expressway owns the ship"), Rider->GetExpressway() == First);
		TestEqual(TEXT("captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);

		// Inside both fields the first keeps the ship, and only its pull acts: the second's MaxPullSpeedMs (10)
		// would aim a different lateral speed.
		const FVector BothFieldsCm(100000.0, OffAxisY, 0.0);
		TestTrue(TEXT("the overlap point is in the second's gate field"),
			SKKBExpresswayMath::Probe(SecondShape, BothFieldsCm).bInField);
		TestTrue(TEXT("the overlap point is in the first's field"),
			SKKBExpresswayMath::Probe(FirstShape, BothFieldsCm).bInField);
		Output = Step(SKKBExpresswayTest::MakeSample(BothFieldsCm));
		TestTrue(TEXT("the first expressway keeps the ship"), Rider->GetExpressway() == First);
		TestEqual(TEXT("still captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the pull is active"), Output.Pull.bActive);
		TestEqual(TEXT("only the first's pull acts"), Output.Pull.TargetMs,
			FVector(0.0, -static_cast<double>(FirstTuning->MaxPullSpeedMs), 0.0), 1.0e-3f);

		// Ride the first, then leave its corridor at the exit into a side exit.
		FSKKBExpresswaySample FirstRide =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		FirstRide.TimeS = ExitTimeS - 0.5;
		Step(FirstRide);
		TestEqual(TEXT("riding the first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FSKKBExpresswaySample FirstExit = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(BothFieldsCm, FVector(6000.0, 0.0, 0.0)),
			FirstFlowCarryMs, FVector::ZeroVector, FirstFlowCarryMs + FirstSlideCarryMs);
		FirstExit.StrafeCarryMs = FirstSlideCarryMs;
		FirstExit.TimeS = ExitTimeS;
		Step(FirstExit);
		TestEqual(TEXT("sideways exit on the first"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		// Out of the first's region a third of the fade in, in the second's field only: the second captures, and the
		// fade keeps the first's snapshot through the owner release. The second's 1 s fade would already be over, and
		// leaving the region has ended the slide's hold, so the slide starts its ease from the first's exit carry.
		const FVector FirstOutsideCm(105000.0, FirstShape.TubeFieldRadiusCm + 1000.0, 0.0);
		const double FirstOutsideTimeS = ExitTimeS + FadeDurationS / 3.0;
		TestTrue(TEXT("the second-field point is outside the first's region"),
			!SKKBExpresswayMath::Probe(FirstShape, FirstOutsideCm).bInRegion);
		TestTrue(TEXT("the second-field point is in the second's gate field"),
			SKKBExpresswayMath::Probe(SecondShape, FirstOutsideCm).bInField);
		FSKKBExpresswaySample SecondField = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FirstOutsideCm),
			FirstFlowCarryMs, FVector::ZeroVector, FirstFlowCarryMs + FirstSlideCarryMs);
		SecondField.StrafeCarryMs = FirstSlideCarryMs;
		SecondField.TimeS = FirstOutsideTimeS;
		Output = Step(SecondField);
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("captured by the second"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestTrue(TEXT("the fade still runs across the release"), Output.Flow.bActive);
		TestEqual(TEXT("the fade keeps the first's curve"), Output.Flow.TargetMs,
			FirstFlowCarryMs * (20.0 / 27.0), 1.0e-2f);
		TestEqual(TEXT("the fade follows its curve"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);
		TestTrue(TEXT("the slide still eases across the release"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the first's exit slide"), Output.Strafe.TargetMs,
			FirstSlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		// Two thirds in, the fade still keeps the first's numbers, not the second's: 372 * 7/27 from the first's
		// curve, and the slide's ease uses the first's 30 m/s^2 (its own duration; the second's 120 would have ended
		// it already).
		FSKKBExpresswaySample TwoThirds = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FirstOutsideCm),
			FirstFlowCarryMs, FVector::ZeroVector, FirstFlowCarryMs + FirstSlideCarryMs);
		TwoThirds.StrafeCarryMs = FirstSlideCarryMs;
		TwoThirds.TimeS = ExitTimeS + 2.0 * FadeDurationS / 3.0;
		Output = Step(TwoThirds);
		TestTrue(TEXT("the fade still runs"), Output.Flow.bActive);
		TestEqual(TEXT("the fade keeps the first's curve"), Output.Flow.TargetMs,
			FirstFlowCarryMs * (7.0 / 27.0), 1.0e-2f);
		TestTrue(TEXT("the slide still eases"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease keeps the first's slide acceleration"), Output.Strafe.TargetMs,
			FirstSlideCarryMs * (7.0 / 27.0), 1.0e-2f);

		// Into the second's corridor: it rides the second's flow.
		Output = Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 50000.0, 0.0), FVector(0.0, 6000.0, 0.0)));
		TestTrue(TEXT("the second expressway still owns the ship"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("riding the second"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow is active"), Output.Flow.bActive);
		TestEqual(TEXT("the flow runs along the second's axis"), Output.Flow.TargetMs,
			FVector(0.0, static_cast<double>(SecondTuning->FlowTopSpeedMs), 0.0), 1.0e-3f);
		TestEqual(TEXT("the second's flow acceleration"), Output.Flow.RateMs2, SecondTuning->FlowAccelMs2, 1.0e-3f);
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

	It("keeps the flow's speed with the ship at once when the gate exit's fade is zero", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->GateExitFadeS = 0.f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FSKKBExpresswayOutput Output = Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs));
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the flow is gone at once"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		ExpectNoFlowOrder(TEXT("zero gate exit fade"), Output);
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

		Rider->StepFromShip();
		TestEqual(TEXT("the ship's position rides the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the flow order is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's velocity picks the ride direction"), Target,
			FVector(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), 1.0e-2f);

		// The nose decides the ride direction when the speed is too low to.
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0),
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Rider->StepFromShip();
		TestEqual(TEXT("still riding at rest"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the flow order is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestEqual(TEXT("the ship's nose picks the ride direction"), Target,
			FVector(-static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), 1.0e-2f);

		// The limit comes from the ship's control numbers: 60 m/s without the afterburner.
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector(37200.0, 0.0, 0.0));
		Rider->NotifyHit();
		Rider->StepFromShip();
		float SpeedMs = 0.f;
		float OverrideRateMs2 = 0.f;
		TestTrue(TEXT("the hit sets the override"), Ship->GetSpeedOverride(SpeedMs, OverrideRateMs2));
		TestEqual(TEXT("the limit is the ship's 60 m/s"), SpeedMs, 60.f, 1.0e-4f);
		TestEqual(TEXT("the rate comes from the ship's 372 m/s"), OverrideRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(312.0, Tuning->HitRecoveryHalfLifeS)), 1.0f);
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
		// The push is the error angle over AlignFullErrorDeg, clamped, then scaled by the assist.
		const float ExpectedTurn = static_cast<float>(
			-FMath::Min(20.0 / static_cast<double>(Tuning->AlignFullErrorDeg), 1.0)
			* static_cast<double>(Tuning->AlignAssist));
		FSKKBExpresswayOutput Output = Step(Sample);
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the align order is active"), Output.Align.bActive);
		TestEqual(TEXT("the push turns left toward the flow"), Output.Align.Turn, ExpectedTurn, 1.0e-5f);
		TestEqual(TEXT("level nose and flow: no pitch"), Output.Align.Pitch, 0.f, 1.0e-5f);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the ship has the align bias"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the ship's push turns left"), Turn, ExpectedTurn, 1.0e-5f);
		TestEqual(TEXT("the ship's push has no pitch"), Pitch, 0.f, 1.0e-5f);

		// Captured: the order is inactive and the bias is cleared on the first non-riding frame.
		Output = Step(SKKBExpresswayTest::MakeSample(
			OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestFalse(TEXT("the align order is inactive when captured"), Output.Align.bActive);
		TestFalse(TEXT("the bias is cleared when captured"), Ship->GetSteerBias(Turn, Pitch));

		// The hit transaction leaves the order inactive and clears the bias on its frame.
		Step(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("riding again"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the bias is back"), Ship->GetSteerBias(Turn, Pitch));
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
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
		Tuning->AlignAssist = SKKBExpresswayTest::FeelDefaults().AlignAssist;
		FSKKBExpresswaySample Reverse = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 0.0, 0.0), FVector(-6000.0, 0.0, 0.0));
		const double Yaw160Deg = FMath::DegreesToRadians(160.0);
		Reverse.Nose = FVector(FMath::Cos(Yaw160Deg), FMath::Sin(Yaw160Deg), 0.0);
		Output = Step(Reverse);
		TestEqual(TEXT("riding toward -X"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow runs toward -X"), Output.Flow.TargetMs,
			FVector(-static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), 1.0e-3f);
		TestTrue(TEXT("the align order is active toward -X"), Output.Align.bActive);
		const float ExpectedTurn = static_cast<float>(
			FMath::Min(20.0 / static_cast<double>(Tuning->AlignFullErrorDeg), 1.0)
			* static_cast<double>(Tuning->AlignAssist));
		TestEqual(TEXT("the push turns right from 160 degrees, toward -X"), Output.Align.Turn, ExpectedTurn, 1.0e-5f);
		TestTrue(TEXT("the ship has the -X bias"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the ship's -X bias turn"), Turn, ExpectedTurn, 1.0e-5f);
	});

	It("slides the ship across the flow with the unblocked stick while riding", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const double HalfSlideMs = static_cast<double>(Tuning->StrafeSpeedMs) * 0.5;
		FSKKBExpresswaySample Sample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		Sample.StickTurn = 0.5f;
		FSKKBExpresswayOutput Output = Step(Sample);
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestTrue(TEXT("the strafe order is active"), Output.Strafe.bActive);
		TestEqual(TEXT("half a turn slides right at half the slide speed"), Output.Strafe.TargetMs,
			FVector(0.0, HalfSlideMs, 0.0), 1.0e-3f);
		TestEqual(TEXT("the slide acceleration"), Output.Strafe.RateMs2, Tuning->StrafeAccelMs2, 1.0e-3f);
		const int32 Blocked = Ship->GetBlockedInput();
		TestTrue(TEXT("the turn is blocked while riding"),
			(Blocked & static_cast<int32>(EFlightInputMask::Turn)) != 0);
		TestTrue(TEXT("the pitch is blocked while riding"),
			(Blocked & static_cast<int32>(EFlightInputMask::Pitch)) != 0);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the strafe order"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestEqual(TEXT("the ship's strafe target"), Target, FVector(0.0, HalfSlideMs, 0.0), 1.0e-3f);
		TestEqual(TEXT("the ship's strafe rate"), RateMs2, Tuning->StrafeAccelMs2, 1.0e-3f);

		// Riding toward -X: right (up x flow) flips to -Y.
		FSKKBExpresswaySample Reverse =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(-6000.0, 0.0, 0.0));
		Reverse.StickTurn = 0.5f;
		Output = Step(Reverse);
		TestEqual(TEXT("riding toward -X"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the flow runs toward -X"), Output.Flow.TargetMs,
			FVector(-static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), 1.0e-3f);
		TestEqual(TEXT("the -X flow's right is -Y"), Output.Strafe.TargetMs, FVector(0.0, -HalfSlideMs, 0.0), 1.0e-3f);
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

		// Off the corridor already outside the actor's region: the slide's hold ends at once and its ease starts from
		// the exit carry, and the block lifts on the first non-Riding frame.
		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);
		const FVector ExitSlideMs(0.0, 20.0, 0.0);
		FSKKBExpresswaySample Leaving = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideRegionPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + ExitSlideMs);
		Leaving.StrafeCarryMs = ExitSlideMs;
		Leaving.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(Leaving);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow eases sideways"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
		TestTrue(TEXT("the slide's ease is ordered"), Output.Strafe.bActive);
		TestEqual(TEXT("it starts from the exit carry"), Output.Strafe.TargetMs, ExitSlideMs, 1.0e-3f);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);
		const int32 LeavingBlocked = Ship->GetBlockedInput();
		TestTrue(TEXT("the block no longer silences the turn"),
			(LeavingBlocked & static_cast<int32>(EFlightInputMask::Turn)) == 0);
		TestTrue(TEXT("the block no longer silences the pitch"),
			(LeavingBlocked & static_cast<int32>(EFlightInputMask::Pitch)) == 0);

		// Under half a metre per second the slide is spent: the order is inactive and the carry cleared.
		FSKKBExpresswaySample Spent = SKKBExpresswayTest::MakeSample(
			OutsideRegionPointCm(Expressway), FVector(6000.0, 0.0, 0.0));
		Spent.StrafeCarryMs = FVector(0.0, 0.4, 0.0);
		Spent.TotalCarryMs = FlowCarryMs + Spent.StrafeCarryMs;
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
		const FVector HitVelocityMs(372.0, 0.0, 0.0);
		const double AbsorbedOwnMs = (HitVelocityMs - ThirdPartyCarryMs).Size();
		TestEqual(TEXT("the hit's own speed absorbs the slide with the flow and pull"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(AbsorbedOwnMs - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS)), 1.0e-2f);
		const double ThirdPartyOnlyMs = (HitVelocityMs - (StrafeCarryMs + ThirdPartyCarryMs)).Size();
		TestTrue(TEXT("not a third-party carry the recovery subtracts"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(ThirdPartyOnlyMs - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS))) > 0.1f);
	});

	It("ends the side exit's fade when the ship re-enters the corridor", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + FVector(0.0, 60.0, 0.0));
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
		TestEqual(TEXT("the flow re-targets along the axis"), Output.Flow.TargetMs, FlowCarryMs, 1.0e-3f);
		TestEqual(TEXT("at the flow acceleration"), Output.Flow.RateMs2, Tuning->FlowAccelMs2, 1.0e-3f);
		TestTrue(TEXT("the slide follows the centred stick"), Output.Strafe.bActive);
		TestEqual(TEXT("the slide's stick target"), Output.Strafe.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the slide acceleration"), Output.Strafe.RateMs2, Tuning->StrafeAccelMs2, 1.0e-3f);
	});

	It("absorbs a hit during the side exit's fade", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FVector SlideCarryMs(0.0, 60.0, 0.0);
		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = 10.5;
		Step(ExitSample);
		TestEqual(TEXT("captured on the side exit"), Rider->GetRide(), ESKKBExpresswayRide::Captured);

		// A hit 1 s into the fade absorbs the easing flow and held slide with the rest.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + SlideCarryMs);
		HitSample.StrafeCarryMs = SlideCarryMs;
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
		const FVector SlideCarryMs(0.0, static_cast<double>(Tuning->StrafeSpeedMs), 0.0);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FVector(0.4, 0.0, 0.0), FVector::ZeroVector, FVector(0.4, 0.0, 0.0) + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("the flow is spent at the exit"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("no flow order"), Output.Flow.bActive);
		TestTrue(TEXT("the slide still holds"), Output.Strafe.bActive);
		TestEqual(TEXT("the hold keeps the slide"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("the hold does not move it"), Output.Strafe.RateMs2, 0.f, 1.0e-6f);

		// A hit 1 s later, still in the region and the slide's hold: the slide is absorbed with everything else.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(37200.0, 0.0, 0.0)),
			FVector(0.4, 0.0, 0.0), FVector::ZeroVector, FVector(0.4, 0.0, 0.0) + SlideCarryMs);
		HitSample.StrafeCarryMs = SlideCarryMs;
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
		// The own speed absorbs the slide share: |V|, not |V - slide|.
		const FVector HitVelocityMs = HitSample.VelocityCmS * 0.01;
		const double OwnMs = HitVelocityMs.Size();
		TestEqual(TEXT("the own speed absorbs the slide"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS)), 1.0e-2f);
		const double SlideAsThirdPartyMs = (HitVelocityMs - SlideCarryMs).Size();
		const double ShorterHalfLifeS = static_cast<double>(Tuning->HitRecoveryHalfLifeS) * 0.6;
		TestTrue(TEXT("not the slide as a third-party carry"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(SlideAsThirdPartyMs - HitSample.LimitMs,
				ShorterHalfLifeS))) > 0.1f);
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
		const FVector SlideCarryMs(0.0, static_cast<double>(Tuning->StrafeSpeedMs), 0.0);
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideRegionPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FVector(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0), FVector::ZeroVector,
			FVector(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0) + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestFalse(TEXT("the flow is absorbed at once"), Output.Flow.bActive);
		TestTrue(TEXT("the slide eases"), Output.Strafe.bActive);
		TestEqual(TEXT("the ease starts at the exit carry"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);

		// A hit 0.3 s into the ease, already outside the region: absorbed, with the exiting expressway's recorded
		// half-life, not a shorter contrast one.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideRegionPointCm(Expressway), FVector(37200.0, 0.0, 0.0)),
			FVector::ZeroVector, FVector::ZeroVector, SlideCarryMs);
		HitSample.StrafeCarryMs = SlideCarryMs;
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
		const double OwnMs = (HitSample.VelocityCmS * 0.01).Size();
		TestEqual(TEXT("the own speed absorbs the slide"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - HitSample.LimitMs,
				Tuning->HitRecoveryHalfLifeS)), 1.0e-2f);
		const double ShorterHalfLifeS = static_cast<double>(Tuning->HitRecoveryHalfLifeS) * 0.6;
		TestTrue(TEXT("not a shorter contrast half-life"), FMath::Abs(Output.HitRateMs2
			- static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - HitSample.LimitMs,
				ShorterHalfLifeS))) > 0.1f);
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

		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FVector SlideCarryMs(0.0, static_cast<double>(Tuning->StrafeSpeedMs), 0.0);
		const double EaseDurationS = 1.5 * SlideCarryMs.Size() / static_cast<double>(Tuning->StrafeAccelMs2);
		const double ExitTimeS = 10.5;

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = ExitTimeS - 0.5;
		Step(RidingSample);
		TestEqual(TEXT("riding first"), Rider->GetRide(), ESKKBExpresswayRide::Riding);

		// No fade: the flow is absorbed at the exit frame (it stays with the body), and the slide still eases from
		// the exit carry over its own duration.
		FSKKBExpresswaySample ExitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs + SlideCarryMs);
		ExitSample.StrafeCarryMs = SlideCarryMs;
		ExitSample.TimeS = ExitTimeS;
		FSKKBExpresswayOutput Output = Step(ExitSample);
		TestEqual(TEXT("captured off the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the flow is gone at once"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("no flow order is set"), Output.Flow.bActive);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestFalse(TEXT("the ship's flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestTrue(TEXT("the slide still eases"), Output.Strafe.bActive);
		TestEqual(TEXT("from the exit carry"), Output.Strafe.TargetMs, SlideCarryMs, 1.0e-3f);
		TestEqual(TEXT("at the side fade's rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample HalfEase = ExitSample;
		HalfEase.TimeS = ExitTimeS + EaseDurationS * 0.5;
		Output = Step(HalfEase);
		TestEqual(TEXT("halfway through the ease"), Output.Strafe.TargetMs, SlideCarryMs * 0.5, 1.0e-2f);

		// Past the ease's duration the carry is still there: the zero target keeps easing it, and only a spent carry
		// ends it (the same rule as the flow's fade).
		FSKKBExpresswaySample Ended = ExitSample;
		Ended.TimeS = ExitTimeS + EaseDurationS + 0.5;
		Output = Step(Ended);
		TestTrue(TEXT("the slide keeps easing past its duration"), Output.Strafe.bActive);
		TestEqual(TEXT("past the duration the target is zero"), Output.Strafe.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the tail follows at the fade rate"), Output.Strafe.RateMs2, 10000.f, 1.0e-3f);

		FSKKBExpresswaySample Spent = Ended;
		Spent.StrafeCarryMs = FVector(0.0, 0.4, 0.0);
		Spent.TotalCarryMs = FlowCarryMs + Spent.StrafeCarryMs;
		Spent.TimeS = Ended.TimeS + 0.1;
		Output = Step(Spent);
		TestFalse(TEXT("a spent slide ends the ease"), Output.Strafe.bActive);
	});

	It("holds no slide at a gate exit and eases the flow to the end of the curve, then the spent carry", [this]()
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
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const double FadeDurationS = static_cast<double>(Tuning->GateExitFadeS);
		FSKKBExpresswaySample GateSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		GateSample.TimeS = 10.5;
		FSKKBExpresswayOutput Output = Step(GateSample);
		TestEqual(TEXT("gate cooldown"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the gate fade"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);
		TestTrue(TEXT("the gate fade order is active"), Output.Flow.bActive);
		TestEqual(TEXT("the gate fade starts at the exit carry"), Output.Flow.TargetMs, FlowCarryMs, 1.0e-3f);
		TestFalse(TEXT("the slide is not held"), Output.Strafe.bActive);

		// The curve's end is not the carry's end (the side exit's rule): keep the zero target until the carry is spent.
		FSKKBExpresswaySample Ended = GateSample;
		Ended.TimeS = 10.5 + FadeDurationS + 0.5;
		Output = Step(Ended);
		TestTrue(TEXT("the order keeps easing past the curve's end"), Output.Flow.bActive);
		TestEqual(TEXT("past the end the target is zero"), Output.Flow.TargetMs, FVector::ZeroVector, 1.0e-3f);
		TestEqual(TEXT("the tail follows at the curve's rate"), Output.Flow.RateMs2, 10000.f, 1.0e-3f);
		TestEqual(TEXT("the flow is still gate-fading"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);

		FSKKBExpresswaySample Spent = Ended;
		Spent.FlowCarryMs = FVector(0.4, 0.0, 0.0);
		Spent.TotalCarryMs = FVector(0.4, 0.0, 0.0);
		Spent.TimeS = Ended.TimeS + 0.1;
		Output = Step(Spent);
		TestFalse(TEXT("a spent carry ends the fade"), Output.Flow.bActive);
		TestEqual(TEXT("the flow is forgotten"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		ExpectNoFlowOrder(TEXT("spent gate fade"), Output);
	});

	It("gives a short gate exit fade back as a hard brake and keeps the fade's numbers after a tuning edit", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->GateExitFadeS = 0.7f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const double FlowTopMs = static_cast<double>(Tuning->FlowTopSpeedMs);
		const FVector FlowCarryMs(FlowTopMs, 0.0, 0.0);

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample GateSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		GateSample.TimeS = 10.5;
		Step(GateSample);

		// A later edit of the asset does not retune a fade that already started.
		Tuning->GateExitFadeS = 10.f;

		// The curve's steepest slope, at the middle, is 1.5 * V0 / Duration: about 797 m/s^2, a hard brake.
		const double StepS = 0.01;
		GateSample.TimeS = 10.5 + 0.35 - StepS;
		const double Before = Step(GateSample).Flow.TargetMs.X;
		GateSample.TimeS = 10.5 + 0.35 + StepS;
		const double After = Step(GateSample).Flow.TargetMs.X;
		TestEqual(TEXT("the fade keeps its 0.7 s"), (Before - After) / (2.0 * StepS), 1.5 * FlowTopMs / 0.7, 5.0);
		GateSample.TimeS = 10.5 + 0.35;
		TestEqual(TEXT("halfway through the 0.7 s"), Step(GateSample).Flow.TargetMs.X, FlowTopMs * 0.5, 1.0e-2);
	});

	It("absorbs a hit during the gate exit's fade with the exiting expressway's half-life", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		Tuning->HitRecoveryHalfLifeS = 0.5f;
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);

		FSKKBExpresswaySample RidingSample =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0));
		RidingSample.TimeS = 10.0;
		Step(RidingSample);
		FSKKBExpresswaySample GateSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(205000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		GateSample.TimeS = 10.5;
		Step(GateSample);
		TestEqual(TEXT("gate-fading"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);

		// A hit while the ship is still in the gate's region: the flow becomes the ship's own, and the recovery runs.
		FSKKBExpresswaySample HitSample = GateSample;
		HitSample.TimeS = 11.0;
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);
		TestTrue(TEXT("the hit is absorbed"), Output.bAbsorbedHit);
		TestEqual(TEXT("the flow is gone"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestTrue(TEXT("the recovery runs"), Rider->IsRecoveringFromHit());
		TestEqual(TEXT("the recovery uses the half-life recorded at the exit"), Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(372.0 - HitSample.LimitMs, 0.5)), 1.0e-2f);
		ExpectNoFlowOrder(TEXT("after the hit"), Output);
	});

	// R23: the ride acts inside the ship's Tick, between the stick's shaping and the command, so it follows the stick of
	// the frame the ship ticks. Everything below drives the ship's own Tick (AActor::Tick), not the rider.
	It("rides on the stick of the frame the ship ticks, the first frame included", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);

		FFlightControlParams Control;
		Ship->GetEffectiveControlParams(Control);
		const double SlideMs = static_cast<double>(Tuning->StrafeSpeedMs);

		// The first Tick has a stick: no Tick has run before it.
		float Turn = 0.f;
		float Pitch = 0.f;
		TestFalse(TEXT("no stick before the first Tick"), Ship->GetUnblockedStick(Turn, Pitch));
		FFlightRawInput First;
		First.Turn = 0.5f;
		const FFlightCommand FirstShaped = FlightControlMath::ShapeInput(First, Ship->GetBodyParams(), Control);
		TestTrue(TEXT("the shaping leaves a stick to follow"), FMath::Abs(FirstShaped.Turn) > 0.05f);
		Ship->SetDebugInputOverride(true, First);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestEqual(TEXT("riding after the first Tick"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the slide is ordered on the first Tick"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestEqual(TEXT("the first frame's stick slides the ship"), Target,
			SKKBExpresswayMath::StrafeTargetMs(FVector::ForwardVector, FirstShaped.Turn, FirstShaped.Pitch, SlideMs),
			1.0e-3f);

		// The next frame's stick moves the slide in that same Tick: no frame of lag.
		FFlightRawInput Second;
		Second.Turn = -0.8f;
		Second.Pitch = 0.6f;
		const FFlightCommand SecondShaped = FlightControlMath::ShapeInput(Second, Ship->GetBodyParams(), Control);
		Ship->SetDebugInputOverride(true, Second);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestTrue(TEXT("the slide is still ordered"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestEqual(TEXT("the second frame's stick slides the ship in the same Tick"), Target,
			SKKBExpresswayMath::StrafeTargetMs(FVector::ForwardVector, SecondShaped.Turn, SecondShaped.Pitch, SlideMs),
			1.0e-3f);
		TestTrue(TEXT("the ride's block is on while the ship rides"), Ship->GetBlockedInput() != 0);
	});

	It("does not tick on its own: the ship's Tick steps it once", [this]()
	{
		if (!Rider)
		{
			return;
		}
		TestFalse(TEXT("the rider has no tick function of its own"), Rider->PrimaryComponentTick.bCanEverTick);
		const bool bPrerequisite = Ship->PrimaryActorTick.GetPrerequisites().ContainsByPredicate(
			[this](const FTickPrerequisite& Prerequisite)
			{
				return Prerequisite.PrerequisiteTickFunction == &Rider->PrimaryComponentTick;
			});
		TestFalse(TEXT("the ship's tick does not wait for a rider tick"), bPrerequisite);
	});

	// R24.1: a Riding ship's exit is decided from the crossing between the previous and the current sample. Only the
	// gate plane crossed inside the opening is a gate exit; a wall crossed first is a side exit even when the current
	// sample is already past the gate plane.
	It("decides a Riding exit by where the path crossed, not by the current sample alone", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		// The default straight tube: 30 m radius, gates on its mouths, so the opening is 3000 cm across.
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const double OpeningCm = Expressway->GetShape().TubeRadiusCm;
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FVector Velocity(6000.0, 0.0, 0.0);

		// Through the opening: the path crosses gate B's plane 150 cm off the axis.
		Step(SKKBExpresswayTest::MakeSample(FVector(199000.0, 100.0, 0.0), Velocity));
		TestEqual(TEXT("riding near gate B"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		Step(SKKBExpresswayTest::WithCarries(SKKBExpresswayTest::MakeSample(FVector(201000.0, 200.0, 0.0), Velocity),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs));
		TestEqual(TEXT("through the opening is a gate exit"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestEqual(TEXT("the gate fade runs"), Rider->GetFlow(), ESKKBExpresswayFlow::GateFade);

		// Across the wall first: the previous sample is inside, the current one is past the plane and outside the
		// radius, and the straight path crossed the plane outside the opening.
		Rider->ResetRide();
		Step(SKKBExpresswayTest::MakeSample(FVector(199000.0, OpeningCm - 100.0, 0.0), Velocity));
		TestEqual(TEXT("riding near gate B again"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		const FVector PastB(201000.0, OpeningCm + 1000.0, 0.0);
		Step(SKKBExpresswayTest::WithCarries(SKKBExpresswayTest::MakeSample(PastB, Velocity),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs));
		TestEqual(TEXT("across the wall first is a side exit: captured"), Rider->GetRide(),
			ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("the side fade runs, not the gate fade"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		// The same at gate A, the velocity the other way.
		Rider->ResetRide();
		const FVector Reverse(-6000.0, 0.0, 0.0);
		Step(SKKBExpresswayTest::MakeSample(FVector(1000.0, -100.0, 0.0), Reverse));
		TestEqual(TEXT("riding near gate A"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		Step(SKKBExpresswayTest::WithCarries(SKKBExpresswayTest::MakeSample(FVector(-1000.0, -200.0, 0.0), Reverse),
			-FlowCarryMs, FVector::ZeroVector, -FlowCarryMs));
		TestEqual(TEXT("through gate A's opening is a gate exit"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		Rider->ResetRide();
		Step(SKKBExpresswayTest::MakeSample(FVector(1000.0, -(OpeningCm - 100.0), 0.0), Reverse));
		Step(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(-1000.0, -(OpeningCm + 1000.0), 0.0), Reverse),
			-FlowCarryMs, FVector::ZeroVector, -FlowCarryMs));
		TestEqual(TEXT("across the wall first at gate A is a side exit"), Rider->GetRide(),
			ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("with the side fade"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
	});

	It("uses the gate opening, not the tube radius, at a funnelled end", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		// A 20 m opening on a 30 m tube with a 40 m funnel: the corridor narrows to 20 m at the gate.
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning,
			[](ASKKBExpressway& Actor)
			{
				Actor.GateRadiusM = 20.f;
				Actor.TubeRadiusM = 30.f;
				Actor.FunnelLengthM = 40.f;
			});
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);
		const FVector Velocity(6000.0, 0.0, 0.0);

		// Inside the funnel (radius 2125 cm there), the path crosses the plane 2250 cm off the axis: inside the 30 m
		// tube radius, outside the 20 m opening.
		Step(SKKBExpresswayTest::MakeSample(FVector(199500.0, 1900.0, 0.0), Velocity));
		TestEqual(TEXT("riding in the funnel"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		Step(SKKBExpresswayTest::WithCarries(SKKBExpresswayTest::MakeSample(FVector(200500.0, 2600.0, 0.0), Velocity),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs));
		TestEqual(TEXT("outside the gate's own opening is a side exit"), Rider->GetRide(),
			ESKKBExpresswayRide::Captured);
		TestEqual(TEXT("with the side fade"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);
	});

	// R24.2: during a fade the recorded half-life wins over the owner's, and the re-entry lock does not pass to the
	// expressway that captured the ship in the same frame.
	It("keeps the fade's half-life and no lock when another expressway captures the ship in the hit's frame", [this]()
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
		const FVector FlowCarryMs(static_cast<double>(SlowTuning->FlowTopSpeedMs), 0.0, 0.0);

		// Ride the first, leave it sideways: its side fade runs with its own half-life recorded.
		FSKKBExpresswaySample Riding =
			SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0));
		Riding.TimeS = 10.0;
		Step(Riding);
		FSKKBExpresswaySample Exit = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(First), FVector(37200.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		Exit.TimeS = 10.1;
		Step(Exit);
		TestEqual(TEXT("the first's side fade runs"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		// In one frame: out of the first's region, into the second's gate field (captured), and a hit.
		FSKKBExpresswaySample HitSample = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(FVector(0.0, 600000.0, 5000.0), FVector(30000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		HitSample.TimeS = 10.2;
		HitSample.bHit = true;
		const FSKKBExpresswayOutput Output = Step(HitSample);
		TestTrue(TEXT("the second expressway owns the ship"), Rider->GetExpressway() == Second);
		TestTrue(TEXT("the hit was absorbed"), Output.bAbsorbedHit);
		TestTrue(TEXT("the override runs"), Output.bHitOverride);
		const double OwnMs = (HitSample.VelocityCmS * 0.01 - HitSample.TotalCarryMs + HitSample.FlowCarryMs).Size();
		TestEqual(TEXT("the rate keeps the first's recorded half-life, not the capturing second's"),
			Output.HitRateMs2,
			static_cast<float>(SKKBExpresswayMath::FadeRateMs2(OwnMs - HitSample.LimitMs, SlowTuning->HitRecoveryHalfLifeS)),
			1.0e-2f);

		// The lock belonged to the expressway whose flow was absorbed (the first, now left behind): the second is free
		// to carry the ship the moment it is in its corridor.
		FSKKBExpresswaySample InCorridor = SKKBExpresswayTest::MakeSample(
			FVector(0.0, 700000.0, 0.0), FVector(0.0, 6000.0, 0.0));
		InCorridor.TimeS = 10.3;
		Step(InCorridor);
		TestTrue(TEXT("still the second's"), Rider->GetExpressway() == Second);
		TestEqual(TEXT("the second carries the ship: no re-entry lock"), Rider->GetRide(),
			ESKKBExpresswayRide::Riding);
	});

	// R24.3: the ride holds the pitch: the level-off is silenced with the stick. The test world runs no physics, so the
	// nose cannot be seen to drift back to level; what is measured is the command's level-off flag
	// (Telemetry.bAutoLevel), which is what pulls the nose, and the block mask itself. Without the AutoLevel block the
	// mask assertion and the no-assist leg fail (as does the exact-zero spec below); the flag checks of the misaligned
	// and the aligned leg alone would not, because a nose aligned to within float noise still has a non-zero pitch bias,
	// which the pawn already treats as "no level-off".
	It("silences the level-off on a sloped corridor, misaligned, aligned and without assist", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		USKKBExpresswayTuning* NoAssist = MakeTuning();
		NoAssist->AlignAssist = 0.f;
		// 200 m run, 50 m rise: 14.04 degrees.
		const FVector GateB(200000.0, 0.0, 50000.0);
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, GateB, Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const double SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(GateB.Z, GateB.X));
		const FVector Middle = GateB * 0.5;

		FFlightRawInput Centred;
		Ship->SetDebugInputOverride(true, Centred);

		// The ship rides level into the slope: the align bias pushes the nose up, and the level-off is off.
		Ship->SetActorLocationAndRotation(Middle, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestEqual(TEXT("riding the slope"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestFalse(TEXT("misaligned: no auto-level"), Ship->GetTelemetry().bAutoLevel);

		// Aligned: the bias is zero. The pitch must hold across further frames, not drift back to level.
		Ship->SetActorLocationAndRotation(Middle, FRotator(SlopeDeg, 0.0, 0.0), false, nullptr,
			ETeleportType::TeleportPhysics);
		TestEqual(TEXT("the nose is on the slope"), static_cast<double>(Ship->GetFlightForward().Z),
			FMath::Sin(FMath::DegreesToRadians(SlopeDeg)), 1.0e-3);
		for (int32 Frame = 0; Frame < 5; ++Frame)
		{
			static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
			TestFalse(*FString::Printf(TEXT("aligned frame %d: no auto-level"), Frame),
				Ship->GetTelemetry().bAutoLevel);
		}
		TestTrue(TEXT("the ride silences the level-off"),
			(Ship->GetBlockedInput() & static_cast<int32>(EFlightInputMask::AutoLevel)) != 0);

		// With no align assist no bias is ever sent: the pitch must still hold (the entry pitch is the player's).
		Expressway->Tuning = NoAssist;
		Rider->ResetRide();
		Ship->SetActorLocationAndRotation(Middle, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestEqual(TEXT("riding without assist"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestFalse(TEXT("no assist: no auto-level either"), Ship->GetTelemetry().bAutoLevel);
	});

	// R24.4: the component ending while the ship lives leaves nothing of the ride behind.
	It("clears every lever when the component ends while the ship lives on", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}

		// Riding with the nose 20 degrees off: the flow, the slide, the align push and the block are all set.
		FSKKBExpresswaySample Sample = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 500.0, 0.0), FVector(6000.0, 0.0, 0.0));
		const double TwentyDeg = FMath::DegreesToRadians(20.0);
		Sample.Nose = FVector(FMath::Cos(TwentyDeg), FMath::Sin(TwentyDeg), 0.0);
		Sample.StickTurn = 0.5f;
		Step(Sample);
		TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		FVector Target = FVector::ZeroVector;
		float RateMs2 = 0.f;
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the flow is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestTrue(TEXT("the pull is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestTrue(TEXT("the slide is set"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestTrue(TEXT("the align push is set"), Ship->GetSteerBias(Turn, Pitch));
		TestTrue(TEXT("the input is blocked"), Ship->GetBlockedInput() != 0);

		Rider->DestroyComponent();

		TestFalse(TEXT("the flow carry is gone"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, Target, RateMs2));
		TestFalse(TEXT("the pull carry is gone"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, Target, RateMs2));
		TestFalse(TEXT("the slide carry is gone"), Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, Target, RateMs2));
		TestFalse(TEXT("the align push is gone"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the input is unblocked"), Ship->GetBlockedInput(), 0);
	});

	It("clears a running hit override when the component ends while the ship lives on", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		if (!TestTrue(TEXT("a hit recovery is running"), EnterResetStage(4, Expressway)))
		{
			return;
		}
		float SpeedMs = 0.f;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the speed override is set"), Ship->GetSpeedOverride(SpeedMs, RateMs2));

		Rider->DestroyComponent();

		TestFalse(TEXT("the speed override is gone"), Ship->GetSpeedOverride(SpeedMs, RateMs2));
		TestEqual(TEXT("the input is unblocked"), Ship->GetBlockedInput(), 0);
	});

	It("keeps the level-off off when the align bias is exactly zero", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		// A level corridor and a level nose: the pitch error is exactly 0, so the bias is exactly (0, 0). Only the
		// ride's own block keeps the centred stick from levelling the nose.
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		FFlightRawInput Centred;
		Ship->SetDebugInputOverride(true, Centred);
		Ship->SetActorLocationAndRotation(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator,
			false, nullptr, ETeleportType::TeleportPhysics);
		for (int32 Frame = 0; Frame < 3; ++Frame)
		{
			static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
			TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
			float Turn = 1.f;
			float Pitch = 1.f;
			TestTrue(TEXT("the align push is set"), Ship->GetSteerBias(Turn, Pitch));
			TestEqual(TEXT("the pitch push is exactly zero"), Pitch, 0.f, 0.f);
			TestFalse(*FString::Printf(TEXT("frame %d: no auto-level"), Frame), Ship->GetTelemetry().bAutoLevel);
		}
	});

	It("keeps the re-entry lock when the same expressway captures the ship again in the hit's frame", [this]()
	{
		USKKBExpresswayTuning* Tuning = MakeTuning();
		ASKKBExpressway* Expressway = SpawnExpressway(FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		if (!Rider || !TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const FVector FlowCarryMs(static_cast<double>(Tuning->FlowTopSpeedMs), 0.0, 0.0);

		// Ride, leave sideways (its fade runs), leave its region (the owner lets go), then come back in: the same
		// expressway captures the ship again in the very frame a hit lands on the ship, whose flow it was.
		FSKKBExpresswaySample Riding = SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		Riding.TimeS = 10.0;
		Step(Riding);
		FSKKBExpresswaySample Exit = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		Exit.TimeS = 10.1;
		Step(Exit);
		FSKKBExpresswaySample Away = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideRegionPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		Away.TimeS = 10.2;
		Step(Away);
		TestNull(TEXT("the owner let the ship go"), Rider->GetExpressway());
		TestEqual(TEXT("the fade still runs"), Rider->GetFlow(), ESKKBExpresswayFlow::SideFade);

		FSKKBExpresswaySample Back = SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(OutsideCorridorPointCm(Expressway), FVector(6000.0, 0.0, 0.0)),
			FlowCarryMs, FVector::ZeroVector, FlowCarryMs);
		Back.TimeS = 10.3;
		Back.bHit = true;
		const FSKKBExpresswayOutput Output = Step(Back);
		TestTrue(TEXT("the same expressway owns the ship again"), Rider->GetExpressway() == Expressway);
		TestTrue(TEXT("the hit was absorbed"), Output.bAbsorbedHit);

		// The flow was this expressway's own: it is locked until the ship has left its corridor once.
		FSKKBExpresswaySample InCorridor = SKKBExpresswayTest::MakeSample(
			FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0));
		InCorridor.TimeS = 10.4;
		Step(InCorridor);
		TestEqual(TEXT("the ship may not ride it again yet"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
