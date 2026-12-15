#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBSpeedMeterMotion.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSpeedMeterMotionSpec, "SKKB.Hud.SpeedMeter.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBSpeedMeterMotionParams Params;
	FSKKBSpeedMeterMotionState State;
	TArray<float> Thresholds;

	FSKKBSpeedMeterMotionOutput Step(float Energy01, bool bAfterburner, float DeltaSeconds = 0.f)
	{
		return SKKBSpeedMeterMotion::Step(State, Energy01, bAfterburner, DeltaSeconds, Params, Thresholds);
	}

END_DEFINE_SPEC(FSKKBSpeedMeterMotionSpec)

void FSKKBSpeedMeterMotionSpec::Define()
{
	BeforeEach([this]()
	{
		Params = FSKKBSpeedMeterMotionParams();
		State = FSKKBSpeedMeterMotionState();
		Thresholds = {1.f / 3.f, 0.75f};
	});

	It("is level 0 below the first threshold", [this]()
	{
		TestEqual(TEXT("below"), SKKBSpeedMeterMotion::Level(0.3f, Thresholds), 0);
	});

	It("is level 1 on and above the first threshold", [this]()
	{
		TestEqual(TEXT("on"), SKKBSpeedMeterMotion::Level(1.f / 3.f, Thresholds), 1);
		TestEqual(TEXT("above"), SKKBSpeedMeterMotion::Level(0.5f, Thresholds), 1);
		TestEqual(TEXT("below second"), SKKBSpeedMeterMotion::Level(0.74f, Thresholds), 1);
	});

	It("is level 2 on and above the second threshold", [this]()
	{
		TestEqual(TEXT("on"), SKKBSpeedMeterMotion::Level(0.75f, Thresholds), 2);
		TestEqual(TEXT("above"), SKKBSpeedMeterMotion::Level(1.f, Thresholds), 2);
	});

	It("starts the rainbow when the displayed energy is at least 0.99", [this]()
	{
		TestFalse(TEXT("below"), Step(0.98f, false).bRainbow);
		State = FSKKBSpeedMeterMotionState();
		TestTrue(TEXT("at full"), Step(1.f, false).bRainbow);
	});

	It("starts the rainbow only after the displayed energy catches up", [this]()
	{
		Step(0.5f, false);
		TestFalse(TEXT("first frame toward full"), Step(1.f, false, 0.016f).bRainbow);
		bool bRainbow = false;
		for (int32 Index = 0; Index < 200; ++Index)
		{
			bRainbow = Step(1.f, false, 0.016f).bRainbow;
		}
		TestTrue(TEXT("displayed caught up"), bRainbow);
		TestTrue(TEXT("stays while burning as the energy falls"), Step(0.5f, true, 0.016f).bRainbow);
	});

	It("snaps the displayed energy on the first step", [this]()
	{
		TestEqual(TEXT("not started"), State.DisplayedEnergy01, -1.f);
		const FSKKBSpeedMeterMotionOutput Output = Step(0.7f, false, 0.016f);
		TestEqual(TEXT("output"), Output.DisplayedEnergy01, 0.7f);
		TestEqual(TEXT("state"), State.DisplayedEnergy01, 0.7f);
	});

	It("moves the displayed energy toward the target without reaching it", [this]()
	{
		Step(0.2f, false, 0.016f);
		const float Displayed = Step(0.8f, false, 0.016f).DisplayedEnergy01;
		TestTrue(TEXT("moved up"), Displayed > 0.2f);
		TestTrue(TEXT("short of the target"), Displayed < 0.8f);
		const float Lower = Step(0.f, false, 0.016f).DisplayedEnergy01;
		TestTrue(TEXT("moved down"), Lower < Displayed && Lower > 0.f);
	});

	It("converges the displayed energy on the target", [this]()
	{
		Step(0.2f, false, 0.016f);
		float Displayed = 0.f;
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Displayed = Step(0.8f, false, 0.016f).DisplayedEnergy01;
		}
		TestEqual(TEXT("converged"), Displayed, 0.8f, 1e-3f);
	});

	It("takes the level from the displayed energy", [this]()
	{
		TestEqual(TEXT("snapped high"), Step(0.9f, false, 0.016f).Level, 2);
		TestEqual(TEXT("real energy is low, displayed is still high"), Step(0.1f, false, 0.016f).Level, 2);
	});

	It("puts the displayed energy at the target when the interp speed is 0", [this]()
	{
		Params.FillInterpSpeed = 0.f;
		Step(0.2f, false, 0.016f);
		TestEqual(TEXT("at target"), Step(0.8f, false, 0.016f).DisplayedEnergy01, 0.8f);
	});

	It("approaches with a snap on first use", [this]()
	{
		TestEqual(TEXT("snap"), SKKBSpeedMeterMotion::Approach(-1.f, 0.4f, 0.016f, 8.f), 0.4f);
		const float Next = SKKBSpeedMeterMotion::Approach(0.f, 1.f, 0.016f, 8.f);
		TestTrue(TEXT("moves"), Next > 0.f && Next < 1.f);
	});

	It("ramps the impulse over the last stretch below the maximum", [this]()
	{
		TestEqual(TEXT("below the ramp"), SKKBSpeedMeterMotion::Impulse01(100.f, 120.f, 5.f), 0.f);
		TestEqual(TEXT("mid ramp"), SKKBSpeedMeterMotion::Impulse01(117.5f, 120.f, 5.f), 0.5f);
		TestEqual(TEXT("at the maximum"), SKKBSpeedMeterMotion::Impulse01(120.f, 120.f, 5.f), 1.f);
		TestEqual(TEXT("above the maximum"), SKKBSpeedMeterMotion::Impulse01(130.f, 120.f, 5.f), 1.f);
	});

	It("switches the impulse at the maximum when the ramp is 0", [this]()
	{
		TestEqual(TEXT("below"), SKKBSpeedMeterMotion::Impulse01(119.f, 120.f, 0.f), 0.f);
		TestEqual(TEXT("at"), SKKBSpeedMeterMotion::Impulse01(120.f, 120.f, 0.f), 1.f);
		TestEqual(TEXT("above"), SKKBSpeedMeterMotion::Impulse01(121.f, 120.f, 0.f), 1.f);
	});

	It("measures the speed above the ring maximum", [this]()
	{
		TestEqual(TEXT("below the maximum"), SKKBSpeedMeterMotion::OverSpeed01(97.f, 100.f, 120.f), 0.f);
		TestEqual(TEXT("at the maximum"), SKKBSpeedMeterMotion::OverSpeed01(100.f, 100.f, 120.f), 0.f);
		TestEqual(TEXT("half way"), SKKBSpeedMeterMotion::OverSpeed01(110.f, 100.f, 120.f), 0.5f);
		TestEqual(TEXT("at the limit"), SKKBSpeedMeterMotion::OverSpeed01(120.f, 100.f, 120.f), 1.f);
		TestEqual(TEXT("above the limit"), SKKBSpeedMeterMotion::OverSpeed01(150.f, 100.f, 120.f), 1.f);
	});

	It("keeps the rainbow while burning as the energy falls", [this]()
	{
		Step(1.f, false);
		TestTrue(TEXT("burning at 0.5"), Step(0.5f, true, 0.016f).bRainbow);
	});

	It("ends the rainbow when burning stops", [this]()
	{
		Step(1.f, false);
		Step(0.5f, true, 0.016f);
		TestFalse(TEXT("burn stopped"), Step(0.5f, false, 0.016f).bRainbow);
	});

	It("does not start the rainbow by burning from below full", [this]()
	{
		TestFalse(TEXT("burning at 0.5"), Step(0.5f, true, 0.016f).bRainbow);
	});

	It("does not burn on an empty bar", [this]()
	{
		const FSKKBSpeedMeterMotionOutput Output = Step(0.f, true, 0.016f);
		TestFalse(TEXT("not burning"), Output.bBurning);
		TestEqual(TEXT("no glow"), Output.Glow01, 0.f);
	});

	It("peaks the pulse at 0 s and keeps it within 0..1", [this]()
	{
		TestEqual(TEXT("peak at 0 s"), SKKBSpeedMeterMotion::Pulse01(0.f, Params.BurnFlashHz, Params), 1.f);
		bool bWithinRange = true;
		const float Period = 1.f / Params.BurnFlashHz;
		for (int32 Index = 0; Index <= 100; ++Index)
		{
			const float Pulse = SKKBSpeedMeterMotion::Pulse01(Period * Index / 100.f, Params.BurnFlashHz, Params);
			bWithinRange &= Pulse >= 0.f && Pulse <= 1.f;
		}
		TestTrue(TEXT("within 0..1"), bWithinRange);
	});

	It("pulses the whole bar and glows the head while burning", [this]()
	{
		Step(0.5f, true, 0.f);
		const FSKKBSpeedMeterMotionOutput Output = Step(0.5f, true, 0.1f);
		TestEqual(TEXT("flash follows the pulse"), Output.Flash01, SKKBSpeedMeterMotion::Pulse01(0.1f, Params.BurnFlashHz, Params));
		TestEqual(TEXT("head glow"), Output.HeadGlow01, 1.f);
	});

	It("leaves the outer glow dark when its switch is off", [this]()
	{
		Params.bBurnFlashGlow = false;
		Step(0.5f, true, 0.f);
		const FSKKBSpeedMeterMotionOutput Output = Step(0.5f, true, 0.1f);
		const float Pulse = SKKBSpeedMeterMotion::Pulse01(0.1f, Params.BurnFlashHz, Params);
		TestEqual(TEXT("glow"), Output.Glow01, 0.f);
		TestEqual(TEXT("fill flash still pulses"), Output.Flash01, Pulse);
		TestEqual(TEXT("text still scales"), Output.TextScale, 1.f + Params.TextPulseAmount * Pulse, 1e-4f);
		TestEqual(TEXT("head glow"), Output.HeadGlow01, 1.f);
	});

	It("shows neither burn effect while not burning", [this]()
	{
		const FSKKBSpeedMeterMotionOutput Output = Step(0.5f, false, 0.016f);
		TestEqual(TEXT("flash"), Output.Flash01, 0.f);
		TestEqual(TEXT("head glow"), Output.HeadGlow01, 0.f);
	});

	It("scales the text on the first burning frame and not otherwise", [this]()
	{
		TestEqual(TEXT("not burning"), Step(0.5f, false, 0.016f).TextScale, 1.f);
		TestEqual(TEXT("first burning frame"), Step(0.5f, true, 0.016f).TextScale, 1.f + Params.TextPulseAmount);
	});

	It("puts the glow switch first in the group and gates the glow opacity", [this]()
	{
		const UScriptStruct* ParamsStruct = FSKKBSpeedMeterMotionParams::StaticStruct();
		TestEqual(TEXT("first property"), ParamsStruct->PropertyLink->GetFName(), FName(TEXT("bBurnFlashGlow")));
		const FProperty* Opacity = ParamsStruct->FindPropertyByName(TEXT("GlowMaxOpacity"));
		TestNotNull(TEXT("glow opacity property"), Opacity);
#if WITH_METADATA
		if (Opacity)
		{
			TestEqual(TEXT("edit condition"), Opacity->GetMetaData(TEXT("EditCondition")), FString(TEXT("bBurnFlashGlow")));
		}
#endif
	});

	It("splits the drift value into the filling level and its fill", [this]()
	{
		const auto Check = [this](const TCHAR* Label, float Value, int32 Segment, float Fill, bool bBack)
		{
			const FSKKBRoundLook Look = SKKBSpeedMeterMotion::DriftLook(Value);
			TestEqual(FString::Printf(TEXT("%s segment"), Label), Look.Segment, Segment);
			TestEqual(FString::Printf(TEXT("%s fill"), Label), Look.SegmentFill01, Fill, 1e-3f);
			TestEqual(FString::Printf(TEXT("%s back"), Label), Look.bHasBack, bBack);
		};
		Check(TEXT("empty"), 0.f, 0, 0.f, false);
		Check(TEXT("half of level 0"), 0.5f / 3.f, 0, 0.5f, false);
		Check(TEXT("half of level 1"), 1.5f / 3.f, 1, 0.5f, true);
		Check(TEXT("half of level 2"), 2.5f / 3.f, 2, 0.5f, true);
		Check(TEXT("full"), 1.f, 2, 1.f, true);
		Check(TEXT("exactly one third"), 1.f / 3.f, 1, 0.f, true);
		Check(TEXT("exactly two thirds"), 2.f / 3.f, 2, 0.f, true);
		Check(TEXT("below range"), -1.f, 0, 0.f, false);
		Check(TEXT("above range"), 2.f, 2, 1.f, true);
	});

	It("splits the speed into the cruise, boost and expressway rounds", [this]()
	{
		const auto Check = [this](float SpeedMs, int32 Segment, float Fill, bool bBack, bool bRainbow)
		{
			const FSKKBRoundLook Look = SKKBSpeedMeterMotion::DialLook(SpeedMs, 69.f, 127.f, 372.f);
			const FString Label = FString::Printf(TEXT("%.1f m/s"), SpeedMs);
			TestEqual(Label + TEXT(" round"), Look.Segment, Segment);
			TestEqual(Label + TEXT(" fill"), Look.SegmentFill01, Fill, 1e-3f);
			TestEqual(Label + TEXT(" back"), Look.bHasBack, bBack);
			TestEqual(Label + TEXT(" rainbow"), Look.bRainbow, bRainbow);
		};
		Check(0.f, 0, 0.f, false, false);
		Check(34.5f, 0, 0.5f, false, false);
		Check(69.f, 1, 0.f, true, false);
		Check(98.f, 1, 0.5f, true, false);
		Check(127.f, 2, 0.f, true, false);
		Check(249.5f, 2, 0.5f, true, false);
		Check(372.f, 2, 1.f, true, true);
		Check(500.f, 2, 1.f, true, true);
		Check(-5.f, 0, 0.f, false, false);
	});

	It("starts the dial rainbow at 99 % of the expressway round", [this]()
	{
		const float RainbowFromMs = 127.f + (372.f - 127.f) * 0.99f;
		TestFalse(TEXT("just below"), SKKBSpeedMeterMotion::DialLook(RainbowFromMs - 0.5f, 69.f, 127.f, 372.f).bRainbow);
		TestTrue(TEXT("at"), SKKBSpeedMeterMotion::DialLook(RainbowFromMs + 0.01f, 69.f, 127.f, 372.f).bRainbow);
	});

	It("runs the drift rainbow from a displayed value of 0.99", [this]()
	{
		TestFalse(TEXT("0.98"), SKKBSpeedMeterMotion::DriftLook(0.98f).bRainbow);
		TestTrue(TEXT("0.99"), SKKBSpeedMeterMotion::DriftLook(0.99f).bRainbow);
		TestTrue(TEXT("full"), SKKBSpeedMeterMotion::DriftLook(1.f).bRainbow);
	});

	It("restarts the burn seconds on a second burn", [this]()
	{
		Step(0.5f, true, 0.016f);
		Step(0.5f, true, 0.3f);
		Step(0.5f, false, 0.016f);
		TestEqual(TEXT("seconds reset"), State.BurnSeconds, 0.f);
		Step(0.5f, true, 0.016f);
		TestEqual(TEXT("first frame of second burn"), State.BurnSeconds, 0.f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
