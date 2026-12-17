#include "Misc/AutomationTest.h"

#include <limits>

#include "FlightTelemetry.h"
#include "Ship/Exhaust/SKKBExhaustDrive.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"
#include "Ship/SKKBShipTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBExhaustDriveSpec, "SKKB.Ship.Exhaust.Drive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/**
	 * The spec's tuning: the prototype tuning, which gives the golden ramps (rise 2.2/s, fall 1.8/s, burner 0.3 s,
	 * warp fade 0.5 s, warp cycle 1.5 s, 30 Hz). The warp's minimum speed is set here because this spec asserts on
	 * it; the shared helper leaves it at the class default for the tests that do not.
	 */
	USKKBShipTuning* MakeDriveTuning()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		Tuning->ExhaustWarpMinSpeedMs = 200.f;
		return Tuning;
	}

	/** Advances Drive by each step in StepSeconds in order, with the same input, and returns the final levels. */
	const FSKKBExhaustLevels& Run(FSKKBExhaustDrive& Drive, const FSKKBExhaustInput& Input,
		const USKKBShipTuning& Tuning, const TArray<float>& StepSeconds)
	{
		const FSKKBExhaustLevels* Levels = &Drive.GetLevels();
		for (const float StepSecond : StepSeconds)
		{
			Levels = &Drive.Advance(Input, StepSecond, Tuning);
		}
		return *Levels;
	}

	/** TestEqual for a drive level, at the spec's 1e-5 tolerance. */
	void TestLevel(const TCHAR* What, const float Actual, const float Expected)
	{
		TestEqual(What, Actual, Expected, 1e-5f);
	}

	/** TestEqual for the motion clock, at 1e-9 s. */
	void TestMotionTime(const TCHAR* What, const FSKKBExhaustLevels& Levels, const double Expected)
	{
		TestEqual(What, Levels.MotionTimeS, Expected, 1e-9);
	}

	/** TestEqual for the step counter. */
	void TestStep(const TCHAR* What, const FSKKBExhaustLevels& Levels, const int32 Expected)
	{
		TestEqual(What, static_cast<int32>(Levels.Step), Expected);
	}

END_DEFINE_SPEC(FSKKBExhaustDriveSpec)

void FSKKBExhaustDriveSpec::Define()
{
	It("rises at the rise rate", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.f;

		Run(Drive, Input, *Tuning, { 0.1f, 0.1f, 0.1f });
		TestLevel(TEXT("throttle after 0.3 s"), Drive.GetLevels().Throttle, 0.66f);

		Run(Drive, Input, *Tuning, { 0.1f, 0.1f });
		TestLevel(TEXT("throttle after 0.5 s"), Drive.GetLevels().Throttle, 1.f);
	});

	It("falls at the fall rate", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.f;
		Run(Drive, Input, *Tuning, { 1.f });

		Input.Throttle = 0.f;
		Run(Drive, Input, *Tuning, { 0.25f });
		TestLevel(TEXT("throttle after 0.25 s falling"), Drive.GetLevels().Throttle, 0.55f);
	});

	It("ramps the burner over its time", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.bAfterburner = true;

		Run(Drive, Input, *Tuning, { 0.1f });
		TestLevel(TEXT("burner after 0.1 s"), Drive.GetLevels().Burner, 0.333333f);

		Run(Drive, Input, *Tuning, { 0.2f });
		TestLevel(TEXT("burner after 0.3 s"), Drive.GetLevels().Burner, 1.f);
	});

	It("boost at zero throttle", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.BoostRemaining = 1.f;
		Input.BoostPower = 0.6f;

		Run(Drive, Input, *Tuning, { 0.15f });
		TestLevel(TEXT("burner after 0.15 s"), Drive.GetLevels().Burner, 0.5f);

		Run(Drive, Input, *Tuning, { 0.15f });
		const FSKKBExhaustLevels& Levels = Drive.GetLevels();
		TestLevel(TEXT("burner after 0.3 s"), Levels.Burner, 0.6f);
		TestLevel(TEXT("throttle stays 0"), Levels.Throttle, 0.f);
		TestLevel(TEXT("effective throttle"), Levels.EffTh(), 0.6f);
		TestLevel(TEXT("effective level"), Levels.EffLevel(), 0.81f);
	});

	It("ignores a stale BoostPower", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.BoostRemaining = 1.f;
		Input.BoostPower = 0.6f;
		Run(Drive, Input, *Tuning, { 0.3f });

		// The boost has ended, but BoostPower still holds its last value: only BoostRemaining keeps it alive.
		Input.BoostRemaining = 0.f;
		Run(Drive, Input, *Tuning, { 0.3f });
		TestLevel(TEXT("burner after the boost ends"), Drive.GetLevels().Burner, 0.f);
	});

	It("lets the afterburner beat a weaker boost", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.bAfterburner = true;
		Input.BoostRemaining = 1.f;
		Input.BoostPower = 0.3f;

		Run(Drive, Input, *Tuning, { 0.3f });
		TestLevel(TEXT("burner with the afterburner held"), Drive.GetLevels().Burner, 1.f);
	});

	It("follows a small boost", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.BoostRemaining = 1.f;
		Input.BoostPower = 0.05f;

		Run(Drive, Input, *Tuning, { 0.3f });
		TestLevel(TEXT("burner at a small boost"), Drive.GetLevels().Burner, 0.05f);
	});

	It("ramps the afterburner mix over the burner time", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.bAfterburner = true;

		Run(Drive, Input, *Tuning, { 0.1f });
		TestLevel(TEXT("afterburner mix after 0.1 s"), Drive.GetLevels().AfterburnerMix, 0.333333f);

		Run(Drive, Input, *Tuning, { 0.2f });
		TestLevel(TEXT("afterburner mix after 0.3 s"), Drive.GetLevels().AfterburnerMix, 1.f);

		Input.bAfterburner = false;
		Run(Drive, Input, *Tuning, { 0.15f });
		TestLevel(TEXT("afterburner mix falls with the afterburner released"), Drive.GetLevels().AfterburnerMix, 0.5f);

		Run(Drive, Input, *Tuning, { 0.15f });
		TestLevel(TEXT("afterburner mix after 0.3 s released"), Drive.GetLevels().AfterburnerMix, 0.f);
	});

	It("leaves the afterburner mix at 0 in a drift boost", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.BoostRemaining = 1.f;
		Input.BoostPower = 1.f;

		Run(Drive, Input, *Tuning, { 0.3f });
		TestLevel(TEXT("burner in a drift boost"), Drive.GetLevels().Burner, 1.f);
		TestLevel(TEXT("afterburner mix in a drift boost"), Drive.GetLevels().AfterburnerMix, 0.f);
	});

	It("warps only when riding fast", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.bRiding = true;
		Input.SpeedMs = 250.f;
		Input.Throttle = 0.f;

		Run(Drive, Input, *Tuning, { 0.25f });
		const FSKKBExhaustLevels& Levels = Drive.GetLevels();
		TestLevel(TEXT("throttle rises to the warp target"), Levels.Throttle, 0.55f);
		TestLevel(TEXT("warp mix fades in"), Levels.WarpMix, 0.5f);
	});

	It("warps from exactly 200 m/s", [this]()
	{
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 0.f;

		{
			FSKKBExhaustDrive Drive;
			Input.bRiding = true;
			Input.SpeedMs = 200.f;
			Run(Drive, Input, *Tuning, { 0.25f });
			TestLevel(TEXT("warp mix at exactly 200 m/s"), Drive.GetLevels().WarpMix, 0.5f);
		}
		{
			FSKKBExhaustDrive Drive;
			Input.bRiding = true;
			Input.SpeedMs = 199.9f;
			Run(Drive, Input, *Tuning, { 0.25f });
			TestLevel(TEXT("warp mix just under 200 m/s"), Drive.GetLevels().WarpMix, 0.f);
			TestLevel(TEXT("throttle just under 200 m/s"), Drive.GetLevels().Throttle, 0.f);
		}
		{
			FSKKBExhaustDrive Drive;
			Input.bRiding = false;
			Input.SpeedMs = 250.f;
			Run(Drive, Input, *Tuning, { 0.25f });
			TestLevel(TEXT("warp mix when not riding"), Drive.GetLevels().WarpMix, 0.f);
		}
	});

	It("fades the warp out after leaving", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.bRiding = true;
		Input.SpeedMs = 250.f;
		Run(Drive, Input, *Tuning, { 0.5f });

		Input.bRiding = false;
		Run(Drive, Input, *Tuning, { 0.25f });
		TestLevel(TEXT("warp mix 0.25 s after leaving"), Drive.GetLevels().WarpMix, 0.5f);

		Run(Drive, Input, *Tuning, { 0.25f });
		TestLevel(TEXT("warp mix 0.5 s after leaving"), Drive.GetLevels().WarpMix, 0.f);
	});

	It("cycles the warp phase", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		Run(Drive, Input, *Tuning, { 0.75f });
		TestLevel(TEXT("phase after 0.75 s"), Drive.GetLevels().WarpPhase, 0.5f);

		Run(Drive, Input, *Tuning, { 0.75f });
		TestLevel(TEXT("phase after 1.5 s"), Drive.GetLevels().WarpPhase, 0.f);
	});

	It("steps at 30 Hz", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		Run(Drive, Input, *Tuning, { 0.04f });
		TestStep(TEXT("step after 0.04 s"), Drive.GetLevels(), 1);

		Run(Drive, Input, *Tuning, { 0.1f });
		TestStep(TEXT("step after 0.14 s"), Drive.GetLevels(), 4);

		Run(Drive, Input, *Tuning, { 0.f });
		TestStep(TEXT("step after a zero step"), Drive.GetLevels(), 4);

		Run(Drive, Input, *Tuning, { 0.5f });
		TestStep(TEXT("step after 0.64 s"), Drive.GetLevels(), 19);
	});

	It("keeps the step remainder across a reset", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		Run(Drive, Input, *Tuning, { 0.04f });
		TestStep(TEXT("step after 0.04 s"), Drive.GetLevels(), 1);

		Drive.Reset();
		Run(Drive, Input, *Tuning, { 0.03f });
		TestStep(TEXT("step after the reset and 0.03 s"), Drive.GetLevels(), 2);
	});

	It("bounds the cadence", [this]()
	{
		USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		// 1000 Hz clamps to 120: 0.105 s holds twelve whole periods.
		Tuning->ExhaustRerollHz = 1000.f;
		FSKKBExhaustDrive FastDrive;
		Run(FastDrive, Input, *Tuning, { 0.105f });
		TestStep(TEXT("1000 Hz clamps to 120"), FastDrive.GetLevels(), 12);

		// 0 Hz clamps to 1: 0.5 s is no whole period, a further 0.6 s is one.
		Tuning->ExhaustRerollHz = 0.f;
		FSKKBExhaustDrive SlowDrive;
		Run(SlowDrive, Input, *Tuning, { 0.5f });
		TestStep(TEXT("0 Hz clamps to 1: 0.5 s"), SlowDrive.GetLevels(), 0);

		Run(SlowDrive, Input, *Tuning, { 0.6f });
		TestStep(TEXT("0 Hz clamps to 1: 1.1 s"), SlowDrive.GetLevels(), 1);
	});

	It("advances the motion time by the sum of the steps", [this]()
	{
		USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		// Every step is a power-of-two fraction, so the float steps add up exactly in double.
		FSKKBExhaustDrive UnevenDrive;
		Run(UnevenDrive, Input, *Tuning, { 0.5f, 0.25f, 0.1875f });
		TestMotionTime(TEXT("motion time after three uneven steps"), UnevenDrive.GetLevels(), 0.9375);

		TArray<float> SmallSteps;
		SmallSteps.Init(0.015625f, 60);
		FSKKBExhaustDrive SmallDrive;
		Run(SmallDrive, Input, *Tuning, SmallSteps);
		TestMotionTime(TEXT("motion time after 60 small steps"), SmallDrive.GetLevels(), 0.9375);

		Tuning->ExhaustRerollHz = 120.f;
		FSKKBExhaustDrive FastCadenceDrive;
		Run(FastCadenceDrive, Input, *Tuning, SmallSteps);
		TestMotionTime(TEXT("motion time at 120 Hz"), FastCadenceDrive.GetLevels(), 0.9375);

		Tuning->ExhaustRerollHz = 0.f;
		FSKKBExhaustDrive SlowCadenceDrive;
		Run(SlowCadenceDrive, Input, *Tuning, SmallSteps);
		TestMotionTime(TEXT("motion time at 0 Hz"), SlowCadenceDrive.GetLevels(), 0.9375);
	});

	It("does nothing on a zero step", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.f;
		Input.bRiding = true;
		Input.SpeedMs = 250.f;
		Run(Drive, Input, *Tuning, { 0.25f });
		const FSKKBExhaustLevels Before = Drive.GetLevels();

		// A different input, but no time at all: no level and no step may move.
		Input.Throttle = 0.f;
		Input.bAfterburner = true;
		Input.bRiding = false;
		Input.SpeedMs = 0.f;
		Drive.Advance(Input, 0.f, *Tuning);
		TestLevel(TEXT("throttle on a zero step"), Drive.GetLevels().Throttle, Before.Throttle);
		TestLevel(TEXT("burner on a zero step"), Drive.GetLevels().Burner, Before.Burner);
		TestLevel(TEXT("afterburner mix on a zero step"), Drive.GetLevels().AfterburnerMix, Before.AfterburnerMix);
		TestLevel(TEXT("warp mix on a zero step"), Drive.GetLevels().WarpMix, Before.WarpMix);
		TestLevel(TEXT("warp phase on a zero step"), Drive.GetLevels().WarpPhase, Before.WarpPhase);
		TestStep(TEXT("step on a zero step"), Drive.GetLevels(), static_cast<int32>(Before.Step));
		TestMotionTime(TEXT("motion time on a zero step"), Drive.GetLevels(), Before.MotionTimeS);

		Drive.Advance(Input, -1.f, *Tuning);
		TestLevel(TEXT("throttle on a negative step"), Drive.GetLevels().Throttle, Before.Throttle);
		TestLevel(TEXT("burner on a negative step"), Drive.GetLevels().Burner, Before.Burner);
		TestLevel(TEXT("warp mix on a negative step"), Drive.GetLevels().WarpMix, Before.WarpMix);
		TestLevel(TEXT("warp phase on a negative step"), Drive.GetLevels().WarpPhase, Before.WarpPhase);
		TestStep(TEXT("step on a negative step"), Drive.GetLevels(), static_cast<int32>(Before.Step));
		TestMotionTime(TEXT("motion time on a negative step"), Drive.GetLevels(), Before.MotionTimeS);
	});

	It("ignores a non-finite step", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.f;
		Input.bRiding = true;
		Input.SpeedMs = 250.f;
		Run(Drive, Input, *Tuning, { 0.25f });
		const FSKKBExhaustLevels Before = Drive.GetLevels();

		// A different input and an infinite or NaN step: like no time at all, nothing may move.
		Input.Throttle = 0.f;
		Input.bAfterburner = true;
		Input.bRiding = false;
		Input.SpeedMs = 0.f;
		const float NonFiniteSteps[] = {
			std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(),
			std::numeric_limits<float>::quiet_NaN(),
		};
		for (const float StepSeconds : NonFiniteSteps)
		{
			Drive.Advance(Input, StepSeconds, *Tuning);
			TestLevel(TEXT("throttle on a non-finite step"), Drive.GetLevels().Throttle, Before.Throttle);
			TestLevel(TEXT("burner on a non-finite step"), Drive.GetLevels().Burner, Before.Burner);
			TestLevel(TEXT("warp mix on a non-finite step"), Drive.GetLevels().WarpMix, Before.WarpMix);
			TestLevel(TEXT("warp phase on a non-finite step"), Drive.GetLevels().WarpPhase, Before.WarpPhase);
			TestStep(TEXT("step on a non-finite step"), Drive.GetLevels(), static_cast<int32>(Before.Step));
			TestMotionTime(TEXT("motion time on a non-finite step"), Drive.GetLevels(), Before.MotionTimeS);
		}
	});

	It("keeps a huge step finite", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;

		// A finite step whose whole periods exceed the uint32 count saturates the counter instead of converting out
		// of range, and leaves a remainder below one period, so the next small step turns it once or twice.
		Drive.Advance(Input, 1e30f, *Tuning);
		const FSKKBExhaustLevels& AfterHuge = Drive.GetLevels();
		TestEqual(TEXT("the saturated step count"), static_cast<int64>(AfterHuge.Step),
			static_cast<int64>(MAX_uint32));
		TestTrue(TEXT("the warp phase stays finite"), FMath::IsFinite(AfterHuge.WarpPhase));
		TestTrue(TEXT("the warp phase stays a fraction"), AfterHuge.WarpPhase >= 0.f && AfterHuge.WarpPhase < 1.f);
		TestTrue(TEXT("the motion time stays finite"), FMath::IsFinite(AfterHuge.MotionTimeS));

		const uint32 StepAfterHuge = AfterHuge.Step;
		Drive.Advance(Input, 0.04f, *Tuning);
		const uint32 StepDelta = Drive.GetLevels().Step - StepAfterHuge;
		TestTrue(*FString::Printf(TEXT("0.04 s after the huge step turns it once or twice (turned %u)"), StepDelta),
			StepDelta == 1u || StepDelta == 2u);
	});

	It("clamps the input", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.7f;

		Run(Drive, Input, *Tuning, { 1.f });
		TestLevel(TEXT("throttle clamps to 1"), Drive.GetLevels().Throttle, 1.f);

		Input.Throttle = -0.5f;
		Run(Drive, Input, *Tuning, { 1.f });
		TestLevel(TEXT("throttle clamps to 0"), Drive.GetLevels().Throttle, 0.f);
	});

	It("resets to dark", [this]()
	{
		FSKKBExhaustDrive Drive;
		const USKKBShipTuning* Tuning = MakeDriveTuning();
		FSKKBExhaustInput Input;
		Input.Throttle = 1.f;
		Input.bAfterburner = true;
		Input.bRiding = true;
		Input.SpeedMs = 250.f;
		Run(Drive, Input, *Tuning, { 0.5f });

		const FSKKBExhaustLevels Before = Drive.GetLevels();
		TestTrue(TEXT("the burn is lit before the reset"),
			Before.Throttle > 0.f && Before.Burner > 0.f && Before.AfterburnerMix > 0.f && Before.WarpMix > 0.f);
		TestTrue(TEXT("the step has turned before the reset"), Before.Step > 0u);
		TestTrue(TEXT("the warp phase has moved before the reset"), Before.WarpPhase > 0.f);

		Drive.Reset();
		const FSKKBExhaustLevels& Levels = Drive.GetLevels();
		TestLevel(TEXT("throttle after the reset"), Levels.Throttle, 0.f);
		TestLevel(TEXT("burner after the reset"), Levels.Burner, 0.f);
		TestLevel(TEXT("afterburner mix after the reset"), Levels.AfterburnerMix, 0.f);
		TestLevel(TEXT("warp mix after the reset"), Levels.WarpMix, 0.f);
		TestStep(TEXT("step after the reset"), Levels, static_cast<int32>(Before.Step));
		TestLevel(TEXT("warp phase after the reset"), Levels.WarpPhase, Before.WarpPhase);
		TestMotionTime(TEXT("motion time after the reset"), Levels, Before.MotionTimeS);
	});

	It("smoothsteps the off fade", [this]()
	{
		FSKKBExhaustLevels Levels;
		TestLevel(TEXT("off fade at rest"), Levels.OffFade(), 0.f);

		Levels.Throttle = 0.07f;
		TestLevel(TEXT("off fade at half of its edge"), Levels.OffFade(), 0.5f);

		Levels.Throttle = 0.14f;
		TestLevel(TEXT("off fade at its edge"), Levels.OffFade(), 1.f);

		Levels.Throttle = 0.5f;
		TestLevel(TEXT("off fade above its edge"), Levels.OffFade(), 1.f);
	});

	It("reads the telemetry", [this]()
	{
		FFlightTelemetry Telemetry;
		Telemetry.Throttle = 0.7f;
		Telemetry.bAfterburner = true;
		Telemetry.BoostRemaining = 0.4f;
		Telemetry.BoostPower = 0.55f;
		Telemetry.SpeedMs = 123.5f;

		const FSKKBExhaustInput Input = FSKKBExhaustDrive::InputFrom(Telemetry, true);
		TestLevel(TEXT("throttle copied"), Input.Throttle, 0.7f);
		TestTrue(TEXT("afterburner copied"), Input.bAfterburner);
		TestLevel(TEXT("boost remaining copied"), Input.BoostRemaining, 0.4f);
		TestLevel(TEXT("boost power copied"), Input.BoostPower, 0.55f);
		TestLevel(TEXT("speed copied"), Input.SpeedMs, 123.5f);
		TestTrue(TEXT("riding passed through"), Input.bRiding);
		TestFalse(TEXT("not riding passed through"), FSKKBExhaustDrive::InputFrom(Telemetry, false).bRiding);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
