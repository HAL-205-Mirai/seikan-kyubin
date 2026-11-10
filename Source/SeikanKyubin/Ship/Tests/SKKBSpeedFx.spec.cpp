#include "Misc/AutomationTest.h"

#include "Ship/SKKBShipTuning.h"
#include "Ship/SKKBSpeedFx.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSpeedFxSpec, "SeikanKyubin.Ship.SpeedFx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The numbers the expectations below are worked out from, written out here so they do not move with the game's. */
	USKKBShipTuning* Numbers = nullptr;
	int32 TempTuningCount = 0;
	FSKKBSpeedFx Fx;

	/** A step with the camera at CameraM (metres) and the wing tips 5 m to its sides, so they move together. */
	static FSKKBSpeedFxInput AtCamera(const FVector& CameraM, const float Dt = 0.1f)
	{
		FSKKBSpeedFxInput In;
		In.CameraCm = CameraM * 100.0;
		In.TipLeftCm = In.CameraCm - FVector(0.0, 500.0, 0.0);
		In.TipRightCm = In.CameraCm + FVector(0.0, 500.0, 0.0);
		In.TopSpeedMs = 100.0;
		In.Dt = Dt;
		return In;
	}

	/** A step at ShipSpeedMs with the camera at rest. */
	static FSKKBSpeedFxInput AtShipSpeed(const double ShipSpeedMs)
	{
		FSKKBSpeedFxInput In = AtCamera(FVector::ZeroVector);
		In.ShipSpeedMs = ShipSpeedMs;
		return In;
	}

END_DEFINE_SPEC(FSKKBSpeedFxSpec)

void FSKKBSpeedFxSpec::Define()
{
	BeforeEach([this]()
	{
		Fx = FSKKBSpeedFx();
		Numbers = NewTempShipTuning(*MakeTempShipTuningName(TEXT("SpeedFx"), TempTuningCount));
		Numbers->TrailMinSpeedMs = 30.f;
		Numbers->TrailFullSpeedMs = 60.f;
		Numbers->TrailFollowRate = 0.f; // at once
		Numbers->TrailLifetimeS = 0.8f;
		Numbers->TrailMaxLengthM = 20.f;
		Numbers->TrailJumpResetM = 40.f;
		Numbers->DustMinSpeedMs = 60.f;
		Numbers->DustMaxFlowMs = 180.f;
		Numbers->DustFollowRate = 6.f;
	});

	AfterEach([this]()
	{
		DiscardTempShipTuning(Numbers);
		Numbers = nullptr;
	});

	Describe("the flow", [this]()
	{
		It("is zero on the first step, with nothing to measure from", [this]()
		{
			const FSKKBSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(500.0, 0.0, 0.0)), *Numbers);
			TestTrue(TEXT("no flow"), Frame.FlowMs.IsZero());
		});

		It("is the camera's motion in the world, m/s", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSKKBSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(8.0, -6.0, 0.0)), *Numbers);
			TestTrue(*FString::Printf(TEXT("8 m and -6 m in 0.1 s: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.Equals(FVector(80.0, -60.0, 0.0), 1e-3));
		});

		It("stops at DustMaxFlowMs in the same direction", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSKKBSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(0.0, 30.0, 0.0)), *Numbers);
			TestTrue(*FString::Printf(TEXT("300 m/s flows at 180: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.Equals(FVector(0.0, 180.0, 0.0), 1e-3));
		});
	});

	Describe("the lines' strength", [this]()
	{
		It("eases toward the camera speed's share between DustMinSpeedMs and the top speed", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSKKBSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(8.0, 0.0, 0.0)), *Numbers);
			// 80 m/s is halfway from 60 to 100; one 0.1 s step at 6/s covers 1 - e^-0.6 of the way there.
			TestEqual(TEXT("0.5 x (1 - e^-0.6)"), Frame.DustStrength, 0.225594f, 1e-4f);
		});

		It("stays dark at DustMinSpeedMs", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			TestEqual(TEXT("60 m/s"), Fx.Step(AtCamera(FVector(6.0, 0.0, 0.0)), *Numbers).DustStrength, 0.f);
		});

		It("reaches 1 at the top speed and holds there beyond it", [this]()
		{
			Numbers->DustFollowRate = 0.f; // at once
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			TestEqual(TEXT("100 m/s"), Fx.Step(AtCamera(FVector(10.0, 0.0, 0.0)), *Numbers).DustStrength, 1.f, 1e-4f);
			TestEqual(TEXT("200 m/s"), Fx.Step(AtCamera(FVector(30.0, 0.0, 0.0)), *Numbers).DustStrength, 1.f, 1e-4f);
		});

		It("lands on exactly 0 once it has faded below 1 percent", [this]()
		{
			Numbers->DustFollowRate = 0.f;
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			Fx.Step(AtCamera(FVector(10.0, 0.0, 0.0)), *Numbers);
			Numbers->DustFollowRate = 6.f;
			float Strength = 1.f;
			for (int32 Step = 0; Step < 8; ++Step)
			{
				Strength = Fx.Step(AtCamera(FVector(10.0, 0.0, 0.0)), *Numbers).DustStrength;
			}
			// e^-0.6 per step: 8 steps leave 0.8 percent, under the 1 percent floor.
			TestEqual(TEXT("exactly 0"), Strength, 0.f);
		});

		It("treats a top speed at or under DustMinSpeedMs as a switch at DustMinSpeedMs", [this]()
		{
			Numbers->DustFollowRate = 0.f;
			FSKKBSpeedFxInput Start = AtCamera(FVector::ZeroVector);
			Start.TopSpeedMs = 50.0;
			Fx.Step(Start, *Numbers);
			FSKKBSpeedFxInput Below = AtCamera(FVector(4.0, 0.0, 0.0));
			Below.TopSpeedMs = 50.0;
			TestEqual(TEXT("40 m/s is dark"), Fx.Step(Below, *Numbers).DustStrength, 0.f);
			FSKKBSpeedFxInput Above = AtCamera(FVector(12.0, 0.0, 0.0));
			Above.TopSpeedMs = 50.0;
			TestEqual(TEXT("80 m/s is lit"), Fx.Step(Above, *Numbers).DustStrength, 1.f);
		});
	});

	Describe("the trails", [this]()
	{
		It("are laid above TrailMinSpeedMs", [this]()
		{
			TestFalse(TEXT("30 m/s"), Fx.Step(AtShipSpeed(30.0), *Numbers).bTrailEmit);
			TestTrue(TEXT("31 m/s"), Fx.Step(AtShipSpeed(31.0), *Numbers).bTrailEmit);
		});

		It("make new points as opaque as the speed's share from TrailMinSpeedMs to TrailFullSpeedMs", [this]()
		{
			TestEqual(TEXT("30 m/s"), Fx.Step(AtShipSpeed(30.0), *Numbers).TrailStrength, 0.f);
			TestEqual(TEXT("a third at a drift's 40 m/s"), Fx.Step(AtShipSpeed(40.0), *Numbers).TrailStrength, 1.f / 3.f, 1e-5f);
			TestEqual(TEXT("60 m/s"), Fx.Step(AtShipSpeed(60.0), *Numbers).TrailStrength, 1.f, 1e-5f);
			TestEqual(TEXT("100 m/s"), Fx.Step(AtShipSpeed(100.0), *Numbers).TrailStrength, 1.f, 1e-5f);
		});

		It("ease the opacity toward the speed's share at TrailFollowRate", [this]()
		{
			Numbers->TrailFollowRate = 10.f;
			// One 0.1 s step at 10/s covers 1 - e^-1 of the way.
			TestEqual(TEXT("1 - e^-1"), Fx.Step(AtShipSpeed(60.0), *Numbers).TrailStrength, 0.632121f, 1e-4f);
		});

		It("keep laying while a sudden stop fades the new points out, so the trail ends transparent", [this]()
		{
			Fx.Step(AtShipSpeed(60.0), *Numbers);
			Numbers->TrailFollowRate = 10.f;
			const FSKKBSpeedFxFrame First = Fx.Step(AtShipSpeed(0.0), *Numbers);
			TestTrue(TEXT("still laying"), First.bTrailEmit);
			TestEqual(TEXT("e^-1"), First.TrailStrength, 0.367879f, 1e-4f);
			FSKKBSpeedFxFrame Last;
			for (int32 Step = 0; Step < 4; ++Step)
			{
				Last = Fx.Step(AtShipSpeed(0.0), *Numbers);
			}
			// e^-1 per step: 5 steps leave 0.67 percent, under the 1 percent floor.
			TestEqual(TEXT("exactly 0"), Last.TrailStrength, 0.f);
			TestFalse(TEXT("stopped laying"), Last.bTrailEmit);
		});

		It("treat a TrailFullSpeedMs at or under TrailMinSpeedMs as a switch at TrailMinSpeedMs", [this]()
		{
			Numbers->TrailFullSpeedMs = 30.f;
			TestEqual(TEXT("30 m/s"), Fx.Step(AtShipSpeed(30.0), *Numbers).TrailStrength, 0.f);
			TestEqual(TEXT("31 m/s"), Fx.Step(AtShipSpeed(31.0), *Numbers).TrailStrength, 1.f);
		});

		It("shorten a point's life at speed so a trail stays TrailMaxLengthM long", [this]()
		{
			TestEqual(TEXT("20 m at 40 m/s"), Fx.Step(AtShipSpeed(40.0), *Numbers).TrailLifetimeS, 0.5f, 1e-5f);
			TestEqual(TEXT("20 m at 100 m/s"), Fx.Step(AtShipSpeed(100.0), *Numbers).TrailLifetimeS, 0.2f, 1e-5f);
		});

		It("never let a point outlive TrailLifetimeS", [this]()
		{
			Numbers->TrailMaxLengthM = 100.f;
			TestEqual(TEXT("100 m at 40 m/s would be 2.5 s"), Fx.Step(AtShipSpeed(40.0), *Numbers).TrailLifetimeS, 0.8f, 1e-5f);
		});

		It("report a jump past TrailJumpResetM on either tip, and not at it", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);

			FSKKBSpeedFxInput AtLimit = AtCamera(FVector::ZeroVector);
			AtLimit.TipLeftCm += FVector(4000.0, 0.0, 0.0);
			TestFalse(TEXT("exactly 40 m"), Fx.Step(AtLimit, *Numbers).bTrailJumped);

			FSKKBSpeedFxInput LeftJump = AtLimit;
			LeftJump.TipLeftCm += FVector(4001.0, 0.0, 0.0);
			TestTrue(TEXT("the left tip, 40.01 m"), Fx.Step(LeftJump, *Numbers).bTrailJumped);

			FSKKBSpeedFxInput RightJump = LeftJump;
			RightJump.TipRightCm += FVector(4001.0, 0.0, 0.0);
			TestTrue(TEXT("the right tip, 40.01 m"), Fx.Step(RightJump, *Numbers).bTrailJumped);

			TestFalse(TEXT("the next step has not jumped"), Fx.Step(RightJump, *Numbers).bTrailJumped);
		});
	});

	It("does not read a jump as flow", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSKKBSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(5000.0, 0.0, 0.0)), *Numbers);
		TestTrue(TEXT("jumped"), Frame.bTrailJumped);
		TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		TestEqual(TEXT("no lines"), Frame.DustStrength, 0.f);
	});

	It("does not read a camera cut as flow when the tips stay put", [this]()
	{
		FSKKBSpeedFxInput Start = AtCamera(FVector::ZeroVector);
		Fx.Step(Start, *Numbers);
		FSKKBSpeedFxInput Cut = Start;
		Cut.CameraCm += FVector(5000.0, 0.0, 0.0); // 50 m in 0.1 s
		const FSKKBSpeedFxFrame Frame = Fx.Step(Cut, *Numbers);
		TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		TestEqual(TEXT("no lines"), Frame.DustStrength, 0.f);
		TestFalse(TEXT("the tips did not jump"), Frame.bTrailJumped);
	});

	It("still reads a camera move of exactly TrailJumpResetM as flow", [this]()
	{
		FSKKBSpeedFxInput Start = AtCamera(FVector::ZeroVector);
		Fx.Step(Start, *Numbers);
		FSKKBSpeedFxInput AtLimit = Start;
		AtLimit.CameraCm += FVector(4000.0, 0.0, 0.0); // 40 m in 0.1 s
		const FSKKBSpeedFxFrame Frame = Fx.Step(AtLimit, *Numbers);
		TestTrue(*FString::Printf(TEXT("400 m/s flows at the cap: %s"), *Frame.FlowMs.ToString()),
			Frame.FlowMs.Equals(FVector(180.0, 0.0, 0.0), 1e-3));
		TestFalse(TEXT("the tips did not jump"), Frame.bTrailJumped);
	});

	Describe("while no player flies the ship", [this]()
	{
		It("lays no trail", [this]()
		{
			FSKKBSpeedFxInput In = AtShipSpeed(100.0);
			In.bActive = false;
			TestFalse(TEXT("no new trail"), Fx.Step(In, *Numbers).bTrailEmit);
		});

		It("stops laying trail at once when the player leaves, even with opacity left to fade", [this]()
		{
			Numbers->TrailFollowRate = 10.f;
			TestTrue(TEXT("laying"), Fx.Step(AtShipSpeed(100.0), *Numbers).bTrailEmit);
			FSKKBSpeedFxInput Left = AtShipSpeed(100.0);
			Left.bActive = false;
			const FSKKBSpeedFxFrame Frame = Fx.Step(Left, *Numbers);
			TestFalse(TEXT("no new trail"), Frame.bTrailEmit);
			TestTrue(TEXT("opacity still fading"), Frame.TrailStrength > 0.f);
		});

		It("fades the lines out", [this]()
		{
			Numbers->DustFollowRate = 0.f;
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			TestEqual(TEXT("lit"), Fx.Step(AtCamera(FVector(10.0, 0.0, 0.0)), *Numbers).DustStrength, 1.f, 1e-4f);
			FSKKBSpeedFxInput In = AtCamera(FVector(20.0, 0.0, 0.0));
			In.bActive = false;
			TestEqual(TEXT("dark at 100 m/s"), Fx.Step(In, *Numbers).DustStrength, 0.f);
		});

		It("does not read the camera's move while it was away as flow on the way back", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			FSKKBSpeedFxInput Away = AtCamera(FVector(1.0, 0.0, 0.0));
			Away.bActive = false;
			Fx.Step(Away, *Numbers);
			TestTrue(TEXT("no flow on the first step back"), Fx.Step(AtCamera(FVector(4.0, 0.0, 0.0)), *Numbers).FlowMs.IsZero());
		});

		It("reports a tip jump made across a change of possession", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			FSKKBSpeedFxInput Away = AtCamera(FVector(50.0, 0.0, 0.0));
			Away.bActive = false;
			const FSKKBSpeedFxFrame Frame = Fx.Step(Away, *Numbers);
			TestTrue(TEXT("the tips jumped 50 m in the same step possession changed"), Frame.bTrailJumped);
			TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		});
	});

	It("changes nothing on a step without time", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSKKBSpeedFxFrame Before = Fx.Step(AtCamera(FVector(8.0, 0.0, 0.0)), *Numbers);
		const FSKKBSpeedFxFrame Paused = Fx.Step(AtCamera(FVector(99.0, 0.0, 0.0), 0.f), *Numbers);
		TestTrue(TEXT("the same flow"), Paused.FlowMs.Equals(Before.FlowMs, 1e-9));
		TestEqual(TEXT("the same strength"), Paused.DustStrength, Before.DustStrength);
		const FSKKBSpeedFxFrame After = Fx.Step(AtCamera(FVector(16.0, 0.0, 0.0)), *Numbers);
		TestTrue(*FString::Printf(TEXT("still measured from the last real step: %s"), *After.FlowMs.ToString()),
			After.FlowMs.Equals(FVector(80.0, 0.0, 0.0), 1e-3));
	});

	It("does not report the same jump again on a step without time", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSKKBSpeedFxFrame Jumped = Fx.Step(AtCamera(FVector(50.0, 0.0, 0.0)), *Numbers);
		TestTrue(TEXT("the tips jumped"), Jumped.bTrailJumped);
		const FSKKBSpeedFxFrame Paused = Fx.Step(AtCamera(FVector(99.0, 0.0, 0.0), 0.f), *Numbers);
		TestFalse(TEXT("a zero-time step repeats no jump"), Paused.bTrailJumped);
		TestTrue(TEXT("the same flow"), Paused.FlowMs.Equals(Jumped.FlowMs, 1e-9));
		TestEqual(TEXT("the same strength"), Paused.DustStrength, Jumped.DustStrength);
	});

	It("turns a horizontal FOV and an aspect into the view's extents", [this]()
	{
		// 121.28 deg horizontal at 16:9 is the game's 90 deg vertical: tan(60.64) = 1.77761, and half that height is about 1.
		const FVector2D Game = FSKKBSpeedFx::ViewExtents(121.28f, 16.f / 9.f);
		TestEqual(TEXT("width"), Game.X, 1.77761, 1e-3);
		TestEqual(TEXT("height"), Game.Y, 0.99991, 1e-3);
		const FVector2D NoAspect = FSKKBSpeedFx::ViewExtents(90.f, 0.f);
		TestEqual(TEXT("no aspect: width"), NoAspect.X, 1.0, 1e-5);
		TestEqual(TEXT("no aspect: height"), NoAspect.Y, 1.0, 1e-5);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
