#include "Misc/AutomationTest.h"

#include "FlightTelemetry.h"
#include "Ship/SKKBExhaustFx.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBExhaustFxSpecNumbers
{
	/** The transient tuning's nozzle numbers: idle, full thrust, full burner and the nozzle's own ramps. */
	constexpr float NozzleIdle = 0.4f;
	constexpr float NozzleFull = 2.f;
	constexpr float NozzleBurner = 6.f;
	constexpr float NozzleRiseS = 0.25f;
	constexpr float NozzleFallS = 1.2f;

	/** The transient tuning's plume numbers: length and brightness at full thrust and at full burner. */
	constexpr float PlumeLengthM = 2.f;
	constexpr float PlumeBurnerLengthM = 5.f;
	constexpr float PlumeIntensity = 1.5f;
	constexpr float PlumeBurnerIntensity = 3.f;

	/** The transient tuning's plume fall, s: longer than the motes' and the haze's 0.25 s, and not the default 1. */
	constexpr float PlumeFallS = 0.6f;
}

BEGIN_DEFINE_SPEC(FSKKBExhaustFxSpec, "SKKB.Ship.ExhaustFx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The numbers the expectations below are worked out from, written out here so they do not move with the game's. */
	USKKBShipTuning* Numbers = nullptr;
	int32 TempTuningCount = 0;
	FSKKBExhaustFx Fx;

	/** A step at a throttle, with the afterburner and the boost off unless the test sets them. */
	static FSKKBExhaustInput AtThrottle(const float Throttle, const float Dt = 0.04f)
	{
		FSKKBExhaustInput In;
		In.Throttle = Throttle;
		In.Dt = Dt;
		return In;
	}

	/** In, repeated Steps times; returns the last frame. */
	const FSKKBExhaustFrame& StepN(const int32 Steps, const FSKKBExhaustInput& In)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Fx.Step(In, *Numbers);
		}
		return Fx.GetLast();
	}

	/** The motes and the haze and their two levels are exactly 0; the plume, the nozzle and bLit are not checked. */
	void ExpectFastOff(const TCHAR* Where, const FSKKBExhaustFrame& Frame)
	{
		TestTrue(*FString::Printf(TEXT("%s: ThrustLevel is 0"), Where), Frame.ThrustLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: BurnerLevel is 0"), Where), Frame.BurnerLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: HazeStrength is 0"), Where), Frame.HazeStrength == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: HazeLengthM is 0"), Where), Frame.HazeLengthM == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: HazeWidthM is 0"), Where), Frame.HazeWidthM == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: MotesPerSecond is 0"), Where), Frame.MotesPerSecond == 0.f);
	}

	/** The plume and its two levels are exactly 0. */
	void ExpectPlumeOff(const TCHAR* Where, const FSKKBExhaustFrame& Frame)
	{
		TestTrue(*FString::Printf(TEXT("%s: PlumeThrustLevel is 0"), Where), Frame.PlumeThrustLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: PlumeBurnerLevel is 0"), Where), Frame.PlumeBurnerLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: PlumeLengthM is 0"), Where), Frame.PlumeLengthM == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: PlumeIntensity is 0"), Where), Frame.PlumeIntensity == 0.f);
	}

	/** The plume still fades: its length is above 0 and the frame is lit. */
	void ExpectPlumeFading(const TCHAR* Where, const FSKKBExhaustFrame& Frame)
	{
		TestTrue(*FString::Printf(TEXT("%s: the plume is still above 0: %.6f"), Where, Frame.PlumeLengthM),
			Frame.PlumeLengthM > 0.f);
		TestTrue(*FString::Printf(TEXT("%s: bLit while the plume fades"), Where), Frame.bLit);
	}

	/** The motes, the haze and the plume are exactly 0 and the frame is not lit; the nozzle is not checked. */
	void ExpectLayersOff(const TCHAR* Where, const FSKKBExhaustFrame& Frame)
	{
		TestFalse(*FString::Printf(TEXT("%s: bLit"), Where), Frame.bLit);
		ExpectFastOff(Where, Frame);
		ExpectPlumeOff(Where, Frame);
	}

	/** The plume's length and brightness in Frame are LengthM and Intensity. */
	void ExpectPlume(const TCHAR* Where, const FSKKBExhaustFrame& Frame, const float LengthM, const float Intensity)
	{
		TestEqual(*FString::Printf(TEXT("%s: PlumeLengthM"), Where), Frame.PlumeLengthM, LengthM, 1e-5f);
		TestEqual(*FString::Printf(TEXT("%s: PlumeIntensity"), Where), Frame.PlumeIntensity, Intensity, 1e-5f);
	}

	/** The rest frame: the motes and the haze off, both nozzle levels exactly 0 and the nozzle exactly at idle. */
	void ExpectAtRest(const TCHAR* Where, const FSKKBExhaustFrame& Frame)
	{
		ExpectLayersOff(Where, Frame);
		TestTrue(*FString::Printf(TEXT("%s: NozzleThrustLevel is 0"), Where), Frame.NozzleThrustLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: NozzleBurnerLevel is 0"), Where), Frame.NozzleBurnerLevel == 0.f);
		TestTrue(*FString::Printf(TEXT("%s: NozzleIntensity is the idle %.2f: %.6f"), Where,
			SKKBExhaustFxSpecNumbers::NozzleIdle, Frame.NozzleIntensity),
			Frame.NozzleIntensity == SKKBExhaustFxSpecNumbers::NozzleIdle);
	}

	/** Actual is identical to Expected, field for field. */
	void ExpectSame(const TCHAR* Where, const FSKKBExhaustFrame& Expected, const FSKKBExhaustFrame& Actual)
	{
		TestTrue(*FString::Printf(TEXT("%s: bLit"), Where), Expected.bLit == Actual.bLit);
		TestTrue(*FString::Printf(TEXT("%s: ThrustLevel"), Where), Expected.ThrustLevel == Actual.ThrustLevel);
		TestTrue(*FString::Printf(TEXT("%s: BurnerLevel"), Where), Expected.BurnerLevel == Actual.BurnerLevel);
		TestTrue(*FString::Printf(TEXT("%s: PlumeThrustLevel"), Where),
			Expected.PlumeThrustLevel == Actual.PlumeThrustLevel);
		TestTrue(*FString::Printf(TEXT("%s: PlumeBurnerLevel"), Where),
			Expected.PlumeBurnerLevel == Actual.PlumeBurnerLevel);
		TestTrue(*FString::Printf(TEXT("%s: NozzleThrustLevel"), Where),
			Expected.NozzleThrustLevel == Actual.NozzleThrustLevel);
		TestTrue(*FString::Printf(TEXT("%s: NozzleBurnerLevel"), Where),
			Expected.NozzleBurnerLevel == Actual.NozzleBurnerLevel);
		TestTrue(*FString::Printf(TEXT("%s: NozzleIntensity"), Where), Expected.NozzleIntensity == Actual.NozzleIntensity);
		TestTrue(*FString::Printf(TEXT("%s: HazeStrength"), Where), Expected.HazeStrength == Actual.HazeStrength);
		TestTrue(*FString::Printf(TEXT("%s: HazeLengthM"), Where), Expected.HazeLengthM == Actual.HazeLengthM);
		TestTrue(*FString::Printf(TEXT("%s: HazeWidthM"), Where), Expected.HazeWidthM == Actual.HazeWidthM);
		TestTrue(*FString::Printf(TEXT("%s: MotesPerSecond"), Where), Expected.MotesPerSecond == Actual.MotesPerSecond);
		TestTrue(*FString::Printf(TEXT("%s: PlumeLengthM"), Where), Expected.PlumeLengthM == Actual.PlumeLengthM);
		TestTrue(*FString::Printf(TEXT("%s: PlumeIntensity"), Where), Expected.PlumeIntensity == Actual.PlumeIntensity);
	}

END_DEFINE_SPEC(FSKKBExhaustFxSpec)

void FSKKBExhaustFxSpec::Define()
{
	BeforeEach([this]()
	{
		Fx = FSKKBExhaustFx();
		Numbers = NewTempShipTuning(*MakeTempShipTuningName(TEXT("ExhaustFx"), TempTuningCount));
		Numbers->ExhaustRiseS = 0.08f;
		Numbers->ExhaustFallS = 0.25f;
		Numbers->ExhaustPlumeFallS = SKKBExhaustFxSpecNumbers::PlumeFallS;
		Numbers->ExhaustNozzleIdleIntensity = SKKBExhaustFxSpecNumbers::NozzleIdle;
		Numbers->ExhaustNozzleRiseS = SKKBExhaustFxSpecNumbers::NozzleRiseS;
		Numbers->ExhaustNozzleFallS = SKKBExhaustFxSpecNumbers::NozzleFallS;
		Numbers->GlowThrusterIntensity = SKKBExhaustFxSpecNumbers::NozzleFull;
		Numbers->ExhaustNozzleBurnerIntensity = SKKBExhaustFxSpecNumbers::NozzleBurner;
		Numbers->ExhaustHazeStrength = 0.3f;
		Numbers->ExhaustHazeLengthM = 1.2f;
		Numbers->ExhaustHazeBurnerLengthM = 2.5f;
		Numbers->ExhaustMotesPerSecond = 200.f;
		Numbers->ExhaustMotesBurnerPerSecond = 400.f;
		Numbers->ExhaustMoteLifetimeS = 0.8f;
		Numbers->ExhaustPlumeLengthM = SKKBExhaustFxSpecNumbers::PlumeLengthM;
		Numbers->ExhaustPlumeBurnerLengthM = SKKBExhaustFxSpecNumbers::PlumeBurnerLengthM;
		Numbers->ExhaustPlumeIntensity = SKKBExhaustFxSpecNumbers::PlumeIntensity;
		Numbers->ExhaustPlumeBurnerIntensity = SKKBExhaustFxSpecNumbers::PlumeBurnerIntensity;
	});

	AfterEach([this]()
	{
		DiscardTempShipTuning(Numbers);
		Numbers = nullptr;
	});

	It("rests at the idle glow with no thrust", [this]()
	{
		ExpectAtRest(TEXT("after 1 s at throttle 0"), StepN(25, AtThrottle(0.f)));
	});

	It("ramps up linearly", [this]()
	{
		TestEqual(TEXT("0.04 s of 0.08 s"), Fx.Step(AtThrottle(1.f), *Numbers).ThrustLevel, 0.5f);
		TestEqual(TEXT("another 0.04 s reaches 1"), Fx.Step(AtThrottle(1.f), *Numbers).ThrustLevel, 1.f);
		TestEqual(TEXT("a third step holds at 1"), Fx.Step(AtThrottle(1.f), *Numbers).ThrustLevel, 1.f);
	});

	It("ramps down linearly", [this]()
	{
		TestEqual(TEXT("full first"), Fx.Step(AtThrottle(1.f, 1.f), *Numbers).ThrustLevel, 1.f);
		const FSKKBExhaustFrame Falling = Fx.Step(AtThrottle(0.f, 0.1f), *Numbers);
		TestEqual(TEXT("0.1 s of 0.25 s falls by 0.4"), Falling.ThrustLevel, 0.6f, 1e-5f);
		TestEqual(TEXT("0.1 s of the plume's 0.6 s falls by 1/6"), Falling.PlumeThrustLevel, 0.833333f, 1e-5f);
		const FSKKBExhaustFrame Dark = Fx.Step(AtThrottle(0.f, 0.15f), *Numbers);
		TestTrue(TEXT("another 0.15 s reaches 0"), Dark.ThrustLevel == 0.f);
		TestEqual(TEXT("the plume's level is 1 - 0.25 / 0.6"), Dark.PlumeThrustLevel, 0.583333f, 1e-5f);
		ExpectPlumeFading(TEXT("0.25 s"), Dark);
		const FSKKBExhaustFrame Off = Fx.Step(AtThrottle(0.f, 0.35f), *Numbers);
		TestTrue(TEXT("another 0.35 s ends the plume's fall"), Off.PlumeThrustLevel == 0.f);
		TestFalse(TEXT("bLit"), Off.bLit);
	});

	It("lands exactly on zero in frame-sized steps", [this]()
	{
		TestEqual(TEXT("full first"), Fx.Step(AtThrottle(1.f, 1.f), *Numbers).ThrustLevel, 1.f);
		const FSKKBExhaustFrame Dark = StepN(15, AtThrottle(0.f, 1.f / 60.f));
		TestTrue(TEXT("ThrustLevel is exactly 0"), Dark.ThrustLevel == 0.f);
		ExpectPlumeFading(TEXT("15 frames"), Dark);
		// 36 frames of 1/60 s are the plume's 0.6 s fall: the 35th still fades, the 36th lands on exactly 0.
		ExpectPlumeFading(TEXT("35 frames"), StepN(20, AtThrottle(0.f, 1.f / 60.f)));
		ExpectLayersOff(TEXT("36 frames"), Fx.Step(AtThrottle(0.f, 1.f / 60.f), *Numbers));
	});

	It("brightens the nozzle in its own short rise", [this]()
	{
		// Steps of 0.05 s: the motes and the haze are full after 0.08 s, the nozzle after its 0.25 s.
		FSKKBExhaustFrame Frame = Fx.Step(AtThrottle(1.f, 0.05f), *Numbers);
		TestEqual(TEXT("0.05 s: the fast level is 0.05 / 0.08"), Frame.ThrustLevel, 0.625f, 1e-5f);
		TestEqual(TEXT("0.05 s: the nozzle level is 0.05 / 0.25"), Frame.NozzleThrustLevel, 0.2f, 1e-5f);
		TestEqual(TEXT("0.05 s: the nozzle is 0.4 + 0.2 x (2 - 0.4)"), Frame.NozzleIntensity, 0.72f, 1e-5f);

		Frame = Fx.Step(AtThrottle(1.f, 0.05f), *Numbers);
		TestEqual(TEXT("0.1 s: the fast level is full"), Frame.ThrustLevel, 1.f);
		TestEqual(TEXT("0.1 s: the haze is at full thrust"), Frame.HazeStrength, 0.3f);
		TestEqual(TEXT("0.1 s: the motes are at full thrust"), Frame.MotesPerSecond, 200.f);
		TestEqual(TEXT("0.1 s: the nozzle level is 0.4"), Frame.NozzleThrustLevel, 0.4f, 1e-5f);

		Frame = StepN(2, AtThrottle(1.f, 0.05f));
		TestEqual(TEXT("0.2 s: the nozzle is still rising"), Frame.NozzleThrustLevel, 0.8f, 1e-5f);

		Frame = Fx.Step(AtThrottle(1.f, 0.05f), *Numbers);
		TestTrue(TEXT("0.25 s: the nozzle level is exactly 1"), Frame.NozzleThrustLevel == 1.f);
		TestEqual(TEXT("0.25 s: the nozzle is at GlowThrusterIntensity"), Frame.NozzleIntensity,
			SKKBExhaustFxSpecNumbers::NozzleFull, 1e-5f);
	});

	It("cools the nozzle down slowly", [this]()
	{
		const FSKKBExhaustFrame Full = Fx.Step(AtThrottle(1.f, 1.f), *Numbers);
		TestTrue(TEXT("full first"), Full.ThrustLevel == 1.f && Full.NozzleThrustLevel == 1.f);

		// 0.1 s of the nozzle's 1.2 s fall: 1 - 0.1 / 1.2. The motes and the haze fall at their own 0.25 s.
		FSKKBExhaustFrame Frame = Fx.Step(AtThrottle(0.f, 0.1f), *Numbers);
		TestEqual(TEXT("0.1 s: the nozzle level is 0.9167"), Frame.NozzleThrustLevel, 0.916667f, 1e-5f);
		TestEqual(TEXT("0.1 s: the nozzle is 0.4 + 0.9167 x 1.6"), Frame.NozzleIntensity, 1.866667f, 1e-5f);
		TestEqual(TEXT("0.1 s: the fast level falls by 0.4"), Frame.ThrustLevel, 0.6f, 1e-5f);

		// 0.25 s in: the motes and the haze are off, the plume still fades, the nozzle still glows above idle.
		Frame = Fx.Step(AtThrottle(0.f, 0.15f), *Numbers);
		ExpectFastOff(TEXT("0.25 s"), Frame);
		ExpectPlumeFading(TEXT("0.25 s"), Frame);
		TestEqual(TEXT("0.25 s: the nozzle level is 1 - 0.25 / 1.2"), Frame.NozzleThrustLevel, 0.791667f, 1e-5f);
		TestTrue(*FString::Printf(TEXT("0.25 s: the nozzle is above idle: %.4f"), Frame.NozzleIntensity),
			Frame.NozzleIntensity > SKKBExhaustFxSpecNumbers::NozzleIdle + 1.f);

		// 1.2 s in: the nozzle is back at idle, exactly.
		ExpectAtRest(TEXT("1.2 s"), Fx.Step(AtThrottle(0.f, 0.95f), *Numbers));
	});

	It("cools the nozzle to exactly idle in frame-sized steps", [this]()
	{
		TestEqual(TEXT("full first"), Fx.Step(AtThrottle(1.f, 1.f), *Numbers).NozzleThrustLevel, 1.f);
		// 71 frames of 1/60 s are short of the 1.2 s fall; the 72nd lands on it.
		const FSKKBExhaustFrame Before = StepN(71, AtThrottle(0.f, 1.f / 60.f));
		TestTrue(*FString::Printf(TEXT("71 frames: still cooling: %.6f"), Before.NozzleThrustLevel),
			Before.NozzleThrustLevel > 0.01f);
		ExpectAtRest(TEXT("72 frames"), Fx.Step(AtThrottle(0.f, 1.f / 60.f), *Numbers));
	});

	It("blends", [this]()
	{
		TestEqual(TEXT("half thrust, no burner"), FSKKBExhaustFx::Blend(2.f, 6.f, 0.5f, 0.f), 1.f);
		TestEqual(TEXT("full thrust, half burner"), FSKKBExhaustFx::Blend(2.f, 6.f, 1.f, 0.5f), 4.f);
		TestEqual(TEXT("no thrust, half burner"), FSKKBExhaustFx::Blend(2.f, 6.f, 0.f, 0.5f), 3.f);
		TestEqual(TEXT("off"), FSKKBExhaustFx::Blend(2.f, 6.f, 0.f, 0.f), 0.f);
	});

	It("blends the nozzle from its idle glow", [this]()
	{
		TestTrue(TEXT("at rest it is the idle 0.4"),
			FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 0.f, 0.f) == SKKBExhaustFxSpecNumbers::NozzleIdle);
		TestEqual(TEXT("half thrust: 0.4 + 0.5 x 1.6"), FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 0.5f, 0.f), 1.2f, 1e-5f);
		TestEqual(TEXT("full thrust is GlowThrusterIntensity"), FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 1.f, 0.f),
			SKKBExhaustFxSpecNumbers::NozzleFull, 1e-5f);
		TestEqual(TEXT("full thrust, half burner: 0.4 + Lerp(1.6, 5.6, 0.5)"),
			FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 1.f, 0.5f), 4.f, 1e-5f);
		TestEqual(TEXT("full burner is ExhaustNozzleBurnerIntensity"), FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 1.f, 1.f),
			SKKBExhaustFxSpecNumbers::NozzleBurner, 1e-5f);
		TestEqual(TEXT("a burner at no thrust is the burner's too"), FSKKBExhaustFx::NozzleIntensityAt(*Numbers, 0.f, 1.f),
			SKKBExhaustFxSpecNumbers::NozzleBurner, 1e-5f);
	});

	It("lights the burner on the afterburner", [this]()
	{
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		const FSKKBExhaustFrame& Frame = StepN(25, In);
		TestEqual(TEXT("BurnerLevel"), Frame.BurnerLevel, 1.f);
		TestEqual(TEXT("NozzleBurnerLevel"), Frame.NozzleBurnerLevel, 1.f);
		TestEqual(TEXT("HazeLengthM is the burner's"), Frame.HazeLengthM, 2.5f);
		TestEqual(TEXT("NozzleIntensity is the burner's"), Frame.NozzleIntensity, SKKBExhaustFxSpecNumbers::NozzleBurner);
	});

	It("shifts the colour level with the nozzle's burner", [this]()
	{
		// The colour follows the nozzle's slow burner level, not the motes' fast one.
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		const FSKKBExhaustFrame Frame = Fx.Step(In, *Numbers);
		TestEqual(TEXT("the motes' burner is 0.04 / 0.08"), Frame.BurnerLevel, 0.5f);
		TestEqual(TEXT("the nozzle's burner is 0.04 / 0.25"), Frame.NozzleBurnerLevel, 0.16f, 1e-5f);

		// After the afterburner: the motes' burner is out at 0.25 s, the nozzle's still shifted at 1 - 0.25 / 1.2.
		StepN(24, In);
		In.bAfterburner = false;
		const FSKKBExhaustFrame After = Fx.Step(AtThrottle(1.f, 0.25f), *Numbers);
		TestTrue(TEXT("the motes' burner is out"), After.BurnerLevel == 0.f);
		TestEqual(TEXT("the nozzle's burner is 0.7917"), After.NozzleBurnerLevel, 0.791667f, 1e-5f);
	});

	It("boost at zero throttle", [this]()
	{
		FSKKBExhaustInput Boost = AtThrottle(0.f);
		Boost.BoostRemainingS = 0.6f;
		Boost.BoostPower = 0.5f;
		const FSKKBExhaustFrame& Lit = StepN(25, Boost);
		TestEqual(TEXT("BurnerLevel follows BoostPower"), Lit.BurnerLevel, 0.5f);
		TestEqual(TEXT("ThrustLevel stays 0"), Lit.ThrustLevel, 0.f);
		TestEqual(TEXT("NozzleBurnerLevel follows BoostPower"), Lit.NozzleBurnerLevel, 0.5f);
		TestEqual(TEXT("NozzleIntensity at half burner: 0.4 + 0.5 x 5.6"), Lit.NozzleIntensity, 3.2f, 1e-5f);
		TestTrue(TEXT("bLit"), Lit.bLit);

		// The boost has ended and the throttle is still 0: the motes and the haze are off after ExhaustFallS, the
		// plume's half level is 0.5 - 0.25 / 0.6 on its way down ...
		const FSKKBExhaustFrame Out = Fx.Step(AtThrottle(0.f, 0.25f), *Numbers);
		ExpectFastOff(TEXT("after the fall"), Out);
		TestEqual(TEXT("the plume's burner level is 0.0833"), Out.PlumeBurnerLevel, 0.083333f, 1e-5f);
		ExpectPlume(TEXT("the plume fades: Lerp(0, 5, 0.0833) m"), Out, 0.416667f, 0.25f);
		TestTrue(TEXT("bLit while the plume fades"), Out.bLit);
		TestEqual(TEXT("the nozzle still cools: 0.5 - 0.25 / 1.2"), Out.NozzleBurnerLevel, 0.291667f, 1e-5f);
		TestTrue(*FString::Printf(TEXT("the nozzle is above idle: %.4f"), Out.NozzleIntensity),
			Out.NozzleIntensity > SKKBExhaustFxSpecNumbers::NozzleIdle + 1.f);

		// ... and the plume is off after 0.5 x 0.6 s and the nozzle back at idle once its half level has fallen:
		// 0.5 x 1.2 s after the boost.
		ExpectAtRest(TEXT("0.6 s after the boost"), Fx.Step(AtThrottle(0.f, 0.35f), *Numbers));
	});

	It("ignores a stale BoostPower", [this]()
	{
		FSKKBExhaustInput In = AtThrottle(0.f);
		In.BoostRemainingS = 0.f;
		In.BoostPower = 0.8f;
		ExpectAtRest(TEXT("no boost left"), StepN(25, In));
	});

	It("takes the stronger of afterburner and boost", [this]()
	{
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		In.BoostRemainingS = 0.6f;
		In.BoostPower = 0.3f;
		TestEqual(TEXT("the afterburner's 1 wins"), StepN(25, In).BurnerLevel, 1.f);
	});

	It("grows the plume with the thrust and the burner", [this]()
	{
		// Half thrust: Lerp(0, 2, 0.5) m long at Lerp(0, 1.5, 0.5).
		ExpectPlume(TEXT("half thrust"), StepN(25, AtThrottle(0.5f)), 1.f, 0.75f);
		ExpectPlume(TEXT("full thrust"), StepN(25, AtThrottle(1.f)), SKKBExhaustFxSpecNumbers::PlumeLengthM,
			SKKBExhaustFxSpecNumbers::PlumeIntensity);
		TestTrue(TEXT("full thrust: bLit"), Fx.GetLast().bLit);

		FSKKBExhaustInput Burner = AtThrottle(1.f);
		Burner.bAfterburner = true;
		ExpectPlume(TEXT("full burner"), StepN(25, Burner), SKKBExhaustFxSpecNumbers::PlumeBurnerLengthM,
			SKKBExhaustFxSpecNumbers::PlumeBurnerIntensity);

		// It grows at ExhaustRiseS: one 0.04 s step of the 0.08 s rise from rest is half of full thrust.
		Fx = FSKKBExhaustFx();
		ExpectPlume(TEXT("0.04 s into the rise"), Fx.Step(AtThrottle(1.f), *Numbers), 1.f, 0.75f);
	});

	It("shows the plume on a boost at zero throttle", [this]()
	{
		FSKKBExhaustInput Boost = AtThrottle(0.f);
		Boost.BoostRemainingS = 0.6f;
		Boost.BoostPower = 0.5f;
		const FSKKBExhaustFrame& Lit = StepN(25, Boost);
		TestTrue(TEXT("bLit"), Lit.bLit);
		// No thrust, half burner: Lerp(0, 5, 0.5) m long at Lerp(0, 3, 0.5).
		ExpectPlume(TEXT("half burner at throttle 0"), Lit, 2.5f, 1.5f);
	});

	It("fades the plume over ExhaustPlumeFallS after the motes and the haze stop", [this]()
	{
		FSKKBExhaustInput Burner = AtThrottle(1.f);
		Burner.bAfterburner = true;
		ExpectPlume(TEXT("full burner first"), StepN(25, Burner), SKKBExhaustFxSpecNumbers::PlumeBurnerLengthM,
			SKKBExhaustFxSpecNumbers::PlumeBurnerIntensity);

		// 15 frames of 1/60 s are ExhaustFallS's 0.25 s: the motes and the haze are exactly 0, the plume's levels are
		// 1 - 0.25 / 0.6, and the nozzle is 1 - 0.25 / 1.2 of the way up.
		const FSKKBExhaustFrame Out = StepN(15, AtThrottle(0.f, 1.f / 60.f));
		ExpectFastOff(TEXT("after ExhaustFallS"), Out);
		ExpectPlumeFading(TEXT("after ExhaustFallS"), Out);
		TestEqual(TEXT("after ExhaustFallS: PlumeThrustLevel"), Out.PlumeThrustLevel, 0.583333f, 1e-5f);
		TestEqual(TEXT("after ExhaustFallS: PlumeBurnerLevel"), Out.PlumeBurnerLevel, 0.583333f, 1e-5f);
		TestTrue(*FString::Printf(TEXT("the nozzle is still above idle: %.4f"), Out.NozzleIntensity),
			Out.NozzleIntensity > SKKBExhaustFxSpecNumbers::NozzleIdle + 1.f);

		// 36 frames are ExhaustPlumeFallS's 0.6 s: the 35th still shows the plume, the 36th lands it on exactly 0.
		ExpectPlumeFading(TEXT("35 frames"), StepN(20, AtThrottle(0.f, 1.f / 60.f)));
		ExpectLayersOff(TEXT("after ExhaustPlumeFallS"), Fx.Step(AtThrottle(0.f, 1.f / 60.f), *Numbers));
	});

	It("is half gone half way through ExhaustPlumeFallS", [this]()
	{
		ExpectPlume(TEXT("full thrust first"), StepN(25, AtThrottle(1.f)), SKKBExhaustFxSpecNumbers::PlumeLengthM,
			SKKBExhaustFxSpecNumbers::PlumeIntensity);

		// 18 frames of 1/60 s are half the 0.6 s fall: the plume is half of full thrust's 2 m at half of 1.5.
		const FSKKBExhaustFrame Half = StepN(18, AtThrottle(0.f, 1.f / 60.f));
		TestEqual(TEXT("PlumeThrustLevel is 0.5"), Half.PlumeThrustLevel, 0.5f, 1e-4f);
		TestEqual(TEXT("PlumeLengthM is half of ExhaustPlumeLengthM"), Half.PlumeLengthM,
			0.5f * SKKBExhaustFxSpecNumbers::PlumeLengthM, 1e-4f);
		TestEqual(TEXT("PlumeIntensity is half of ExhaustPlumeIntensity"), Half.PlumeIntensity,
			0.5f * SKKBExhaustFxSpecNumbers::PlumeIntensity, 1e-4f);
		ExpectFastOff(TEXT("half way"), Half);
	});

	It("lets the burner's plume down to full thrust over ExhaustPlumeFallS", [this]()
	{
		FSKKBExhaustInput Burner = AtThrottle(1.f);
		Burner.bAfterburner = true;
		ExpectPlume(TEXT("full burner first"), StepN(25, Burner), SKKBExhaustFxSpecNumbers::PlumeBurnerLengthM,
			SKKBExhaustFxSpecNumbers::PlumeBurnerIntensity);

		// The afterburner goes out at full throttle. 18 frames of 1/60 s (0.3 s): the motes' burner is out after its
		// 0.25 s, the plume's is 0.5, so the plume is Lerp(2, 5, 0.5) m long at Lerp(1.5, 3, 0.5).
		const FSKKBExhaustFrame Half = StepN(18, AtThrottle(1.f, 1.f / 60.f));
		TestTrue(TEXT("half way: the motes' burner is out"), Half.BurnerLevel == 0.f);
		TestEqual(TEXT("half way: the haze is at full thrust"), Half.HazeLengthM, 1.2f);
		TestTrue(TEXT("half way: the plume keeps full thrust"), Half.PlumeThrustLevel == 1.f);
		TestEqual(TEXT("half way: PlumeBurnerLevel"), Half.PlumeBurnerLevel, 0.5f, 1e-4f);
		TestEqual(TEXT("half way: PlumeLengthM"), Half.PlumeLengthM, 3.5f, 1e-4f);
		TestEqual(TEXT("half way: PlumeIntensity"), Half.PlumeIntensity, 2.25f, 1e-4f);

		// 36 frames (0.6 s): the plume is back at full thrust's length, exactly.
		const FSKKBExhaustFrame Full = StepN(18, AtThrottle(1.f, 1.f / 60.f));
		TestTrue(TEXT("after the fall: PlumeBurnerLevel is exactly 0"), Full.PlumeBurnerLevel == 0.f);
		ExpectPlume(TEXT("after the fall"), Full, SKKBExhaustFxSpecNumbers::PlumeLengthM,
			SKKBExhaustFxSpecNumbers::PlumeIntensity);
	});

	It("snaps the plume off with ExhaustPlumeFallS 0", [this]()
	{
		Numbers->ExhaustPlumeFallS = 0.f;
		FSKKBExhaustInput Burner = AtThrottle(1.f);
		Burner.bAfterburner = true;
		ExpectPlume(TEXT("full burner first"), StepN(25, Burner), SKKBExhaustFxSpecNumbers::PlumeBurnerLengthM,
			SKKBExhaustFxSpecNumbers::PlumeBurnerIntensity);

		// One 0.001 s step at throttle 0: the plume is off at once while the motes have barely begun their 0.25 s fall.
		const FSKKBExhaustFrame Out = Fx.Step(AtThrottle(0.f, 0.001f), *Numbers);
		ExpectPlumeOff(TEXT("one step"), Out);
		TestEqual(TEXT("the motes' level is 1 - 0.001 / 0.25"), Out.ThrustLevel, 0.996f, 1e-5f);
		TestTrue(TEXT("bLit while the motes fade"), Out.bLit);
	});

	It("Reset in mid-fade turns the plume off", [this]()
	{
		FSKKBExhaustInput Burner = AtThrottle(1.f);
		Burner.bAfterburner = true;
		StepN(25, Burner);
		// 0.3 s after the release: the motes and the haze are off, the plume is half way down.
		const FSKKBExhaustFrame Fading = StepN(18, AtThrottle(0.f, 1.f / 60.f));
		ExpectFastOff(TEXT("mid-fade"), Fading);
		ExpectPlumeFading(TEXT("mid-fade"), Fading);

		ExpectAtRest(TEXT("Reset's frame"), Fx.Reset(*Numbers));
		ExpectAtRest(TEXT("the step after Reset"), Fx.Step(AtThrottle(0.f, 1.f / 60.f), *Numbers));
	});

	It("caps the motes by their lifetime", [this]()
	{
		Numbers->ExhaustMoteLifetimeS = 3.f;
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		TestEqual(TEXT("min(400, 900/3)"), StepN(25, In).MotesPerSecond, 300.f);
	});

	It("floors the motes' lifetime at 0.1 s for the cap", [this]()
	{
		// 900 / 0.05 would allow 18000 a second; the cap divides by the 0.1 s floor instead.
		Numbers->ExhaustMoteLifetimeS = 0.05f;
		Numbers->ExhaustMotesBurnerPerSecond = 20000.f;
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		TestEqual(TEXT("min(20000, 900/max(0.05, 0.1))"), StepN(25, In).MotesPerSecond, 9000.f);
	});

	It("stops a rise at a target between 0 and 1", [this]()
	{
		// One 0.04 s step of the 0.08 s rise moves 0.5, past the target 0.3: the level stops at 0.3, not at 0.5.
		const FSKKBExhaustFrame Frame = Fx.Step(AtThrottle(0.3f), *Numbers);
		TestEqual(TEXT("ThrustLevel stops at the throttle"), Frame.ThrustLevel, 0.3f);
		TestEqual(TEXT("the plume's level stops at the throttle too"), Frame.PlumeThrustLevel, 0.3f);
	});

	It("holds on Dt <= 0", [this]()
	{
		const FSKKBExhaustFrame Taken = Fx.Step(AtThrottle(1.f), *Numbers);
		TestEqual(TEXT("mid-ramp first"), Taken.ThrustLevel, 0.5f);
		TestEqual(TEXT("the nozzle mid-ramp first"), Taken.NozzleThrustLevel, 0.16f, 1e-5f);

		FSKKBExhaustInput Paused = AtThrottle(1.f);
		Paused.Dt = 0.f;
		ExpectSame(TEXT("Dt 0"), Taken, Fx.Step(Paused, *Numbers));

		FSKKBExhaustInput Backwards = AtThrottle(1.f);
		Backwards.Dt = -1.f;
		ExpectSame(TEXT("Dt -1"), Taken, Fx.Step(Backwards, *Numbers));
	});

	It("clamps bad input", [this]()
	{
		// These pin the levels' output clamp. The clamp on the input throttle cannot be pinned on its own: a target
		// above 1 or below 0 is masked by the output clamp, so no output tells the two apart.
		FSKKBExhaustFrame Frame = Fx.Step(AtThrottle(1.7f, 0.5f), *Numbers);
		TestEqual(TEXT("throttle 1.7 reaches 1"), Frame.ThrustLevel, 1.f);
		TestEqual(TEXT("the nozzle reaches 1, not more"), Frame.NozzleThrustLevel, 1.f);
		TestEqual(TEXT("the plume reaches 1, not more"), Frame.PlumeThrustLevel, 1.f);
		Frame = Fx.Step(AtThrottle(-0.5f, 0.5f), *Numbers);
		TestEqual(TEXT("throttle -0.5 falls to 0"), Frame.ThrustLevel, 0.f);
		TestEqual(TEXT("the nozzle falls toward 0, not below: 1 - 0.5 / 1.2"), Frame.NozzleThrustLevel, 0.583333f, 1e-5f);
		TestEqual(TEXT("the plume falls toward 0, not below: 1 - 0.5 / 0.6"), Frame.PlumeThrustLevel, 0.166667f, 1e-5f);
		Frame = Fx.Step(AtThrottle(-0.5f, 0.5f), *Numbers);
		TestTrue(TEXT("another 0.5 s puts the plume at 0, not below"), Frame.PlumeThrustLevel == 0.f);
		Frame = Fx.Step(AtThrottle(1.f, 0.5f), *Numbers);
		TestEqual(TEXT("a 0.5 s hitch reaches 1, not more"), Frame.ThrustLevel, 1.f);
		TestEqual(TEXT("the nozzle reaches 1 in the hitch, not more"), Frame.NozzleThrustLevel, 1.f);
		TestEqual(TEXT("the plume reaches 1 in the hitch, not more"), Frame.PlumeThrustLevel, 1.f);
	});

	It("jumps with zero ramp times", [this]()
	{
		Numbers->ExhaustRiseS = 0.f;
		Numbers->ExhaustNozzleRiseS = 0.f;
		Numbers->ExhaustNozzleFallS = 0.f;
		const FSKKBExhaustFrame Up = Fx.Step(AtThrottle(1.f, 0.001f), *Numbers);
		TestEqual(TEXT("one 0.001 s step reaches 1"), Up.ThrustLevel, 1.f);
		TestEqual(TEXT("the nozzle too"), Up.NozzleThrustLevel, 1.f);
		TestEqual(TEXT("the plume too: it grows at ExhaustRiseS"), Up.PlumeThrustLevel, 1.f);
		TestEqual(TEXT("the nozzle drops to 0 in one step"), Fx.Step(AtThrottle(0.f, 0.001f), *Numbers).NozzleThrustLevel, 0.f);
	});

	It("Reset", [this]()
	{
		FSKKBExhaustInput In = AtThrottle(1.f);
		In.bAfterburner = true;
		TestEqual(TEXT("lit first"), StepN(25, In).BurnerLevel, 1.f);

		ExpectAtRest(TEXT("Reset's frame"), Fx.Reset(*Numbers));
		ExpectAtRest(TEXT("after Reset"), Fx.GetLast());

		const FSKKBExhaustFrame& After = Fx.Step(In, *Numbers);
		TestEqual(TEXT("ThrustLevel starts from 0"), After.ThrustLevel, 0.5f);
		TestEqual(TEXT("BurnerLevel starts from 0"), After.BurnerLevel, 0.5f);
		TestEqual(TEXT("PlumeThrustLevel starts from 0"), After.PlumeThrustLevel, 0.5f);
		TestEqual(TEXT("PlumeBurnerLevel starts from 0"), After.PlumeBurnerLevel, 0.5f);
		TestEqual(TEXT("NozzleThrustLevel starts from 0"), After.NozzleThrustLevel, 0.16f, 1e-5f);
		TestEqual(TEXT("NozzleBurnerLevel starts from 0"), After.NozzleBurnerLevel, 0.16f, 1e-5f);
	});

	It("Refresh re-reads the numbers", [this]()
	{
		const FSKKBExhaustFrame Full = StepN(25, AtThrottle(1.f));
		TestEqual(TEXT("the nozzle at full thrust first"), Full.NozzleIntensity, SKKBExhaustFxSpecNumbers::NozzleFull);

		// A tuning edit with no step after it (a paused world): the levels stay, the values follow the new numbers.
		Numbers->GlowThrusterIntensity = 3.f;
		Numbers->ExhaustHazeStrength = 0.5f;
		Numbers->ExhaustPlumeLengthM = 4.f;
		const FSKKBExhaustFrame Refreshed = Fx.Refresh(*Numbers);
		TestTrue(TEXT("the levels are kept"), Refreshed.ThrustLevel == 1.f && Refreshed.NozzleThrustLevel == 1.f
			&& Refreshed.BurnerLevel == 0.f && Refreshed.NozzleBurnerLevel == 0.f);
		TestEqual(TEXT("the nozzle reads the new full-thrust number"), Refreshed.NozzleIntensity, 3.f);
		TestEqual(TEXT("the haze reads the new strength"), Refreshed.HazeStrength, 0.5f);
		TestEqual(TEXT("the plume reads the new length"), Refreshed.PlumeLengthM, 4.f);
		ExpectSame(TEXT("GetLast is the refreshed frame"), Refreshed, Fx.GetLast());

		// At rest, an idle edit shows at once.
		Fx.Reset(*Numbers);
		Numbers->ExhaustNozzleIdleIntensity = 0.9f;
		TestEqual(TEXT("the new idle glow"), Fx.Refresh(*Numbers).NozzleIntensity, 0.9f);
	});

	It("reads the telemetry", [this]()
	{
		FFlightTelemetry Telemetry;
		Telemetry.Throttle = 0.4f;
		Telemetry.bAfterburner = true;
		Telemetry.BoostRemaining = 0.2f;
		Telemetry.BoostPower = 0.7f;

		const FSKKBExhaustInput In = FSKKBExhaustFx::InputFromTelemetry(Telemetry, 0.03f);
		TestEqual(TEXT("Throttle"), In.Throttle, 0.4f);
		TestTrue(TEXT("bAfterburner"), In.bAfterburner);
		TestEqual(TEXT("BoostRemainingS"), In.BoostRemainingS, 0.2f);
		TestEqual(TEXT("BoostPower"), In.BoostPower, 0.7f);
		TestEqual(TEXT("Dt"), In.Dt, 0.03f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
