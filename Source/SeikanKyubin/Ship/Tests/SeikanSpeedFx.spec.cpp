#include "Misc/AutomationTest.h"

#include "Ship/SeikanShipTuning.h"
#include "Ship/SeikanSpeedFx.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanSpeedFxSpec, "SeikanKyubin.Ship.SpeedFx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The numbers the expectations below are worked out from, written out here so they do not move with the game's. */
	USeikanShipTuning* Numbers = nullptr;
	FSeikanSpeedFx Fx;

	/** A step with the camera at CameraM (metres) and the wing tips 5 m to its sides, so they move together. */
	static FSeikanSpeedFxInput AtCamera(const FVector& CameraM, const float Dt = 0.1f)
	{
		FSeikanSpeedFxInput In;
		In.CameraCm = CameraM * 100.0;
		In.TipLeftCm = In.CameraCm - FVector(0.0, 500.0, 0.0);
		In.TipRightCm = In.CameraCm + FVector(0.0, 500.0, 0.0);
		In.TopSpeedMs = 100.0;
		In.Dt = Dt;
		return In;
	}

	/** A step at ShipSpeedMs with the camera at rest. */
	static FSeikanSpeedFxInput AtShipSpeed(const double ShipSpeedMs)
	{
		FSeikanSpeedFxInput In = AtCamera(FVector::ZeroVector);
		In.ShipSpeedMs = ShipSpeedMs;
		return In;
	}

END_DEFINE_SPEC(FSeikanSpeedFxSpec)

void FSeikanSpeedFxSpec::Define()
{
	BeforeEach([this]()
	{
		Fx = FSeikanSpeedFx();
		Numbers = NewObject<USeikanShipTuning>();
		Numbers->TrailMinSpeedMs = 40.f;
		Numbers->TrailLifetimeS = 0.8f;
		Numbers->TrailMaxLengthM = 20.f;
		Numbers->TrailJumpResetM = 40.f;
		Numbers->DustMinSpeedMs = 60.f;
		Numbers->DustMaxFlowMs = 180.f;
		Numbers->DustFollowRate = 6.f;
	});

	Describe("the flow", [this]()
	{
		It("is zero on the first step, with nothing to measure from", [this]()
		{
			const FSeikanSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(500.0, 0.0, 0.0)), *Numbers);
			TestTrue(TEXT("no flow"), Frame.FlowMs.IsZero());
		});

		It("is the camera's motion in the world, m/s", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSeikanSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(8.0, -6.0, 0.0)), *Numbers);
			TestTrue(*FString::Printf(TEXT("8 m and -6 m in 0.1 s: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.Equals(FVector(80.0, -60.0, 0.0), 1e-3));
		});

		It("stops at DustMaxFlowMs in the same direction", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSeikanSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(0.0, 30.0, 0.0)), *Numbers);
			TestTrue(*FString::Printf(TEXT("300 m/s flows at 180: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.Equals(FVector(0.0, 180.0, 0.0), 1e-3));
		});
	});

	Describe("the lines' strength", [this]()
	{
		It("eases toward the camera speed's share between DustMinSpeedMs and the top speed", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			const FSeikanSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(8.0, 0.0, 0.0)), *Numbers);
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
			FSeikanSpeedFxInput Start = AtCamera(FVector::ZeroVector);
			Start.TopSpeedMs = 50.0;
			Fx.Step(Start, *Numbers);
			FSeikanSpeedFxInput Below = AtCamera(FVector(4.0, 0.0, 0.0));
			Below.TopSpeedMs = 50.0;
			TestEqual(TEXT("40 m/s is dark"), Fx.Step(Below, *Numbers).DustStrength, 0.f);
			FSeikanSpeedFxInput Above = AtCamera(FVector(12.0, 0.0, 0.0));
			Above.TopSpeedMs = 50.0;
			TestEqual(TEXT("80 m/s is lit"), Fx.Step(Above, *Numbers).DustStrength, 1.f);
		});
	});

	Describe("the trails", [this]()
	{
		It("are laid from TrailMinSpeedMs up", [this]()
		{
			TestFalse(TEXT("39.9 m/s"), Fx.Step(AtShipSpeed(39.9), *Numbers).bTrailEmit);
			TestTrue(TEXT("40 m/s"), Fx.Step(AtShipSpeed(40.0), *Numbers).bTrailEmit);
		});

		It("are still laid down to 0.05 m/s under TrailMinSpeedMs, where a drift's speed sits", [this]()
		{
			TestTrue(TEXT("39.9999 m/s, the drift's telemetry"), Fx.Step(AtShipSpeed(39.9999), *Numbers).bTrailEmit);
			TestTrue(TEXT("39.96 m/s, within the tolerance"), Fx.Step(AtShipSpeed(39.96), *Numbers).bTrailEmit);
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

			FSeikanSpeedFxInput AtLimit = AtCamera(FVector::ZeroVector);
			AtLimit.TipLeftCm += FVector(4000.0, 0.0, 0.0);
			TestFalse(TEXT("exactly 40 m"), Fx.Step(AtLimit, *Numbers).bTrailJumped);

			FSeikanSpeedFxInput LeftJump = AtLimit;
			LeftJump.TipLeftCm += FVector(4001.0, 0.0, 0.0);
			TestTrue(TEXT("the left tip, 40.01 m"), Fx.Step(LeftJump, *Numbers).bTrailJumped);

			FSeikanSpeedFxInput RightJump = LeftJump;
			RightJump.TipRightCm += FVector(4001.0, 0.0, 0.0);
			TestTrue(TEXT("the right tip, 40.01 m"), Fx.Step(RightJump, *Numbers).bTrailJumped);

			TestFalse(TEXT("the next step has not jumped"), Fx.Step(RightJump, *Numbers).bTrailJumped);
		});
	});

	It("does not read a jump as flow", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSeikanSpeedFxFrame Frame = Fx.Step(AtCamera(FVector(5000.0, 0.0, 0.0)), *Numbers);
		TestTrue(TEXT("jumped"), Frame.bTrailJumped);
		TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		TestEqual(TEXT("no lines"), Frame.DustStrength, 0.f);
	});

	It("does not read a camera cut as flow when the tips stay put", [this]()
	{
		FSeikanSpeedFxInput Start = AtCamera(FVector::ZeroVector);
		Fx.Step(Start, *Numbers);
		FSeikanSpeedFxInput Cut = Start;
		Cut.CameraCm += FVector(5000.0, 0.0, 0.0); // 50 m in 0.1 s
		const FSeikanSpeedFxFrame Frame = Fx.Step(Cut, *Numbers);
		TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		TestEqual(TEXT("no lines"), Frame.DustStrength, 0.f);
		TestFalse(TEXT("the tips did not jump"), Frame.bTrailJumped);
	});

	It("still reads a camera move of exactly TrailJumpResetM as flow", [this]()
	{
		FSeikanSpeedFxInput Start = AtCamera(FVector::ZeroVector);
		Fx.Step(Start, *Numbers);
		FSeikanSpeedFxInput AtLimit = Start;
		AtLimit.CameraCm += FVector(4000.0, 0.0, 0.0); // 40 m in 0.1 s
		const FSeikanSpeedFxFrame Frame = Fx.Step(AtLimit, *Numbers);
		TestTrue(*FString::Printf(TEXT("400 m/s flows at the cap: %s"), *Frame.FlowMs.ToString()),
			Frame.FlowMs.Equals(FVector(180.0, 0.0, 0.0), 1e-3));
		TestFalse(TEXT("the tips did not jump"), Frame.bTrailJumped);
	});

	Describe("while no player flies the ship", [this]()
	{
		It("lays no trail", [this]()
		{
			FSeikanSpeedFxInput In = AtShipSpeed(100.0);
			In.bActive = false;
			TestFalse(TEXT("no new trail"), Fx.Step(In, *Numbers).bTrailEmit);
			In = AtShipSpeed(39.9999);
			In.bActive = false;
			TestFalse(TEXT("none within the tolerance either"), Fx.Step(In, *Numbers).bTrailEmit);
		});

		It("fades the lines out", [this]()
		{
			Numbers->DustFollowRate = 0.f;
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			TestEqual(TEXT("lit"), Fx.Step(AtCamera(FVector(10.0, 0.0, 0.0)), *Numbers).DustStrength, 1.f, 1e-4f);
			FSeikanSpeedFxInput In = AtCamera(FVector(20.0, 0.0, 0.0));
			In.bActive = false;
			TestEqual(TEXT("dark at 100 m/s"), Fx.Step(In, *Numbers).DustStrength, 0.f);
		});

		It("does not read the camera's move while it was away as flow on the way back", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			FSeikanSpeedFxInput Away = AtCamera(FVector(1.0, 0.0, 0.0));
			Away.bActive = false;
			Fx.Step(Away, *Numbers);
			TestTrue(TEXT("no flow on the first step back"), Fx.Step(AtCamera(FVector(4.0, 0.0, 0.0)), *Numbers).FlowMs.IsZero());
		});

		It("reports a tip jump made across a change of possession", [this]()
		{
			Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
			FSeikanSpeedFxInput Away = AtCamera(FVector(50.0, 0.0, 0.0));
			Away.bActive = false;
			const FSeikanSpeedFxFrame Frame = Fx.Step(Away, *Numbers);
			TestTrue(TEXT("the tips jumped 50 m in the same step possession changed"), Frame.bTrailJumped);
			TestTrue(*FString::Printf(TEXT("no flow: %s"), *Frame.FlowMs.ToString()), Frame.FlowMs.IsZero());
		});
	});

	It("changes nothing on a step without time", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSeikanSpeedFxFrame Before = Fx.Step(AtCamera(FVector(8.0, 0.0, 0.0)), *Numbers);
		const FSeikanSpeedFxFrame Paused = Fx.Step(AtCamera(FVector(99.0, 0.0, 0.0), 0.f), *Numbers);
		TestTrue(TEXT("the same flow"), Paused.FlowMs.Equals(Before.FlowMs, 1e-9));
		TestEqual(TEXT("the same strength"), Paused.DustStrength, Before.DustStrength);
		const FSeikanSpeedFxFrame After = Fx.Step(AtCamera(FVector(16.0, 0.0, 0.0)), *Numbers);
		TestTrue(*FString::Printf(TEXT("still measured from the last real step: %s"), *After.FlowMs.ToString()),
			After.FlowMs.Equals(FVector(80.0, 0.0, 0.0), 1e-3));
	});

	It("does not report the same jump again on a step without time", [this]()
	{
		Fx.Step(AtCamera(FVector::ZeroVector), *Numbers);
		const FSeikanSpeedFxFrame Jumped = Fx.Step(AtCamera(FVector(50.0, 0.0, 0.0)), *Numbers);
		TestTrue(TEXT("the tips jumped"), Jumped.bTrailJumped);
		const FSeikanSpeedFxFrame Paused = Fx.Step(AtCamera(FVector(99.0, 0.0, 0.0), 0.f), *Numbers);
		TestFalse(TEXT("a zero-time step repeats no jump"), Paused.bTrailJumped);
		TestTrue(TEXT("the same flow"), Paused.FlowMs.Equals(Jumped.FlowMs, 1e-9));
		TestEqual(TEXT("the same strength"), Paused.DustStrength, Jumped.DustStrength);
	});

	It("turns a horizontal FOV and an aspect into the view's extents", [this]()
	{
		// 121.28 deg horizontal at 16:9 is the game's 90 deg vertical: tan(60.64) = 1.77761, and half that height is about 1.
		const FVector2D Game = FSeikanSpeedFx::ViewExtents(121.28f, 16.f / 9.f);
		TestEqual(TEXT("width"), Game.X, 1.77761, 1e-3);
		TestEqual(TEXT("height"), Game.Y, 0.99991, 1e-3);
		const FVector2D NoAspect = FSeikanSpeedFx::ViewExtents(90.f, 0.f);
		TestEqual(TEXT("no aspect: width"), NoAspect.X, 1.0, 1e-5);
		TestEqual(TEXT("no aspect: height"), NoAspect.Y, 1.0, 1e-5);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
