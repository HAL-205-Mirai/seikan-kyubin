#include "Misc/AutomationTest.h"

#include "UI/HudSpeedRequirementWidget.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHudSpeedRequirementSpec, "FlightHUD.Hud.SpeedRequirement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FHudSpeedRequirementState State;

	enum class EStage : uint8 { Arming, Judging, Failed };

	static FHudSpeedRequirement Active(EStage Stage, TOptional<float> GraceLeftS = {})
	{
		FHudSpeedRequirement Requirement;
		Requirement.bActive = true;
		Requirement.bArming = Stage == EStage::Arming;
		Requirement.bFailed = Stage == EStage::Failed;
		Requirement.ThresholdSpeed = 75.f;
		Requirement.GraceLeftS = GraceLeftS;
		return Requirement;
	}

	static FHudSpeedRequirement TimeLimited(EStage Stage, float TimeLeftS, float TimeLimitS = 10.f)
	{
		FHudSpeedRequirement Requirement = Active(Stage);
		Requirement.TimeLeftS = TimeLeftS;
		Requirement.TimeLimitS = TimeLimitS;
		return Requirement;
	}

	/** Seconds of frames at 0.05 s, all with the same input. */
	void Run(const FHudSpeedRequirement& In, float Seconds)
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * 20.f); ++Frame)
		{
			State.Update(In, 0.05f);
		}
	}

	void ExpectOpacities(const TCHAR* What, float Intro, float Bar, float Alert, float Failed)
	{
		TestEqual(FString::Printf(TEXT("%s: intro"), What), State.Intro.Opacity, Intro, 1e-6f);
		TestEqual(FString::Printf(TEXT("%s: bar"), What), State.Bar.Opacity, Bar, 1e-6f);
		TestEqual(FString::Printf(TEXT("%s: countdown"), What), State.Alert.Opacity, Alert, 1e-6f);
		TestEqual(FString::Printf(TEXT("%s: failure"), What), State.Failed.Opacity, Failed, 1e-6f);
	}

END_DEFINE_SPEC(FHudSpeedRequirementSpec)

void FHudSpeedRequirementSpec::Define()
{
	BeforeEach([this]()
	{
		State = FHudSpeedRequirementState();
		State.Tuning.BlinkPeriod = 0.25f;
		State.Tuning.BlinkOffAlpha = 0.2f;
		State.Tuning.FadeTime = 0.15f;
	});

	It("stays hidden without a requirement", [this]()
	{
		Run(FHudSpeedRequirement(), 1.f);
		TestFalse(TEXT("hidden"), State.IsVisible());
		ExpectOpacities(TEXT("nothing"), 0.f, 0.f, 0.f, 0.f);
	});

	It("shows the intro while arming, then cross-fades to the bar", [this]()
	{
		Run(Active(EStage::Arming), 0.2f);
		ExpectOpacities(TEXT("arming"), 1.f, 0.f, 0.f, 0.f);
		Run(Active(EStage::Judging), 0.2f);
		ExpectOpacities(TEXT("judging"), 0.f, 1.f, 0.f, 0.f);
	});

	It("fades in and out with an ease-out within the fade time", [this]()
	{
		State.Update(Active(EStage::Judging), 0.05f);
		TestTrue(TEXT("a third of the fade in is past a third of the opacity"), State.Bar.Opacity > 1.f / 3.f);
		TestTrue(TEXT("still fading in"), State.Bar.Opacity < 1.f);
		Run(Active(EStage::Judging), 0.15f);
		State.Update(FHudSpeedRequirement(), 0.05f);
		TestTrue(TEXT("a third of the fade out is past a third of the drop"), State.Bar.Opacity < 2.f / 3.f);
		TestTrue(TEXT("still fading out"), State.Bar.Opacity > 0.f);
		Run(FHudSpeedRequirement(), 0.15f);
		TestFalse(TEXT("gone after the fade"), State.IsVisible());
	});

	It("blinks the fill and shows the countdown under the threshold", [this]()
	{
		Run(Active(EStage::Judging), 0.2f);
		TestFalse(TEXT("no warning"), State.IsWarning());
		TestEqual(TEXT("solid fill"), State.FillBlinkAlpha(), 1.f, 1e-6f);

		bool bSawOff = false;
		for (int32 Frame = 0; Frame < 10; ++Frame)
		{
			State.Update(Active(EStage::Judging, 3.f), 0.05f);
			bSawOff |= FMath::IsNearlyEqual(State.FillBlinkAlpha(), 0.2f);
		}
		TestTrue(TEXT("warning"), State.IsWarning());
		TestTrue(TEXT("the fill blinks"), bSawOff);
		ExpectOpacities(TEXT("warning"), 0.f, 1.f, 1.f, 0.f);
	});

	It("keeps the last countdown drawn while it fades out over the threshold again", [this]()
	{
		Run(Active(EStage::Judging, 2.4f), 0.2f);
		State.Update(Active(EStage::Judging), 0.05f);
		TestTrue(TEXT("fading out"), State.Alert.Opacity > 0.f && State.Alert.Opacity < 1.f);
		TestEqual(TEXT("last countdown kept"), State.ShownGraceLeftS, 2.4f, 1e-6f);
		TestFalse(TEXT("no warning over the threshold"), State.IsWarning());
	});

	It("replaces the bar with the failure text until the cargo leaves the ship", [this]()
	{
		Run(Active(EStage::Judging, 0.1f), 0.2f);
		Run(Active(EStage::Failed), 0.2f);
		ExpectOpacities(TEXT("failed"), 0.f, 0.f, 0.f, 1.f);
		Run(Active(EStage::Failed), 5.f);
		ExpectOpacities(TEXT("still carried"), 0.f, 0.f, 0.f, 1.f);
		TestTrue(TEXT("the failure is kept"), State.Shown.bFailed);
		Run(FHudSpeedRequirement(), 0.2f);
		TestFalse(TEXT("gone once the cargo left"), State.IsVisible());
	});

	It("shows a new requirement's intro after a failed one", [this]()
	{
		Run(Active(EStage::Failed), 0.5f);
		Run(FHudSpeedRequirement(), 0.5f);
		Run(Active(EStage::Arming), 0.2f);
		ExpectOpacities(TEXT("new pickup"), 1.f, 0.f, 0.f, 0.f);
	});

	It("colours the bar by the room over the threshold", [this]()
	{
		const auto Margin = [](bool bWarning, float Speed) { return static_cast<int32>(FHudSpeedMargin::Of(bWarning, Speed, 75.f, 10.f)); };
		TestEqual(TEXT("85 is safe"), Margin(false, 85.f), static_cast<int32>(EHudSpeedMargin::Safe));
		TestEqual(TEXT("84.9 is risky"), Margin(false, 84.9f), static_cast<int32>(EHudSpeedMargin::Risky));
		TestEqual(TEXT("75 is risky"), Margin(false, 75.f), static_cast<int32>(EHudSpeedMargin::Risky));
		TestEqual(TEXT("a warning wins at any speed"), Margin(true, 90.f), static_cast<int32>(EHudSpeedMargin::Warning));
	});

	It("colours the time limit bar by the share of the limit left", [this]()
	{
		const auto Margin = [](float Fraction) { return static_cast<int32>(FHudSpeedMargin::OfTimeLeft(Fraction, 0.7f, 0.3f)); };
		TestEqual(TEXT("full is safe"), Margin(1.f), static_cast<int32>(EHudSpeedMargin::Safe));
		TestEqual(TEXT("0.7 is safe"), Margin(0.7f), static_cast<int32>(EHudSpeedMargin::Safe));
		TestEqual(TEXT("just under 0.7 is risky"), Margin(0.69f), static_cast<int32>(EHudSpeedMargin::Risky));
		TestEqual(TEXT("0.3 is risky"), Margin(0.3f), static_cast<int32>(EHudSpeedMargin::Risky));
		TestEqual(TEXT("just under 0.3 is warning"), Margin(0.29f), static_cast<int32>(EHudSpeedMargin::Warning));
		TestEqual(TEXT("empty is warning"), Margin(0.f), static_cast<int32>(EHudSpeedMargin::Warning));
	});

	It("blinks the time limit fill only under the warning share", [this]()
	{
		Run(TimeLimited(EStage::Judging, 5.f), 0.2f);
		TestFalse(TEXT("no warning at half"), State.IsWarning());
		TestEqual(TEXT("solid fill"), State.FillBlinkAlpha(), 1.f, 1e-6f);

		bool bSawOff = false;
		for (int32 Frame = 0; Frame < 10; ++Frame)
		{
			State.Update(TimeLimited(EStage::Judging, 2.9f), 0.05f);
			bSawOff |= FMath::IsNearlyEqual(State.FillBlinkAlpha(), 0.2f);
		}
		TestTrue(TEXT("warning under 0.3"), State.IsWarning());
		TestTrue(TEXT("the fill blinks"), bSawOff);
	});

	It("does not blink a time limit bar while arming or failed", [this]()
	{
		Run(TimeLimited(EStage::Arming, 1.f), 0.2f);
		TestFalse(TEXT("no warning while arming"), State.IsWarning());
		Run(TimeLimited(EStage::Failed, 0.f), 0.2f);
		TestFalse(TEXT("no warning once failed"), State.IsWarning());
		TestEqual(TEXT("solid fill"), State.FillBlinkAlpha(), 1.f, 1e-6f);
	});

	It("never shows the countdown line in time limit mode", [this]()
	{
		Run(TimeLimited(EStage::Judging, 1.f), 0.3f);
		ExpectOpacities(TEXT("time limit warning"), 0.f, 1.f, 0.f, 0.f);
	});

	It("fades a text only requirement like a bar, with no countdown line and no warning", [this]()
	{
		const auto TextOnly = [](EStage Stage)
		{
			FHudSpeedRequirement Requirement = Active(Stage);
			Requirement.bTextOnly = true;
			return Requirement;
		};
		Run(TextOnly(EStage::Arming), 0.2f);
		TestTrue(TEXT("intro shown while arming"), State.Intro.Opacity > 0.f);
		TestEqual(TEXT("no bar while arming"), State.Bar.Opacity, 0.f, 1e-6f);

		Run(TextOnly(EStage::Judging), 0.2f);
		TestTrue(TEXT("title shown while judging"), State.Bar.Opacity > 0.f);
		TestEqual(TEXT("no countdown line"), State.Alert.Opacity, 0.f, 1e-6f);
		TestFalse(TEXT("no warning"), State.IsWarning());
		TestEqual(TEXT("solid fill"), State.FillBlinkAlpha(), 1.f, 1e-6f);

		Run(TextOnly(EStage::Failed), 0.2f);
		TestTrue(TEXT("failure shown"), State.Failed.Opacity > 0.f);
		TestEqual(TEXT("title gone"), State.Bar.Opacity, 0.f, 1e-6f);
	});

	It("clamps the remaining share and keeps the last one while the bar fades out", [this]()
	{
		State.Update(TimeLimited(EStage::Judging, 20.f), 0.05f);
		TestEqual(TEXT("over the limit"), State.TimeLeftFraction(), 1.f, 1e-6f);
		State.Update(TimeLimited(EStage::Judging, -1.f), 0.05f);
		TestEqual(TEXT("below zero"), State.TimeLeftFraction(), 0.f, 1e-6f);
		State.Update(TimeLimited(EStage::Judging, 5.f, 0.f), 0.05f);
		TestEqual(TEXT("no limit"), State.TimeLeftFraction(), 1.f, 1e-6f);

		State.Update(TimeLimited(EStage::Judging, 2.f), 0.05f);
		State.Update(FHudSpeedRequirement(), 0.05f);
		TestTrue(TEXT("fading out"), State.Bar.Opacity > 0.f && State.Bar.Opacity < 1.f);
		TestEqual(TEXT("the last share is kept"), State.TimeLeftFraction(), 0.2f, 1e-6f);
	});

	It("spaces the energy pulses back from the head, whatever the fill's length", [this]()
	{
		const TArray<float> Long = FHudEnergyFlow::PulseFronts(1.f, 0.5f, 100.f, 0.f, 300.f);
		if (TestEqual(TEXT("three pulses fit a long fill"), Long.Num(), 3))
		{
			TestEqual(TEXT("half a beat from the head"), Long[0], 250.f, 1e-4f);
			TestEqual(TEXT("one spacing further back"), Long[1], 150.f, 1e-4f);
			TestEqual(TEXT("two spacings further back"), Long[2], 50.f, 1e-4f);
		}
		const TArray<float> Short = FHudEnergyFlow::PulseFronts(1.f, 0.5f, 100.f, 0.f, 120.f);
		if (TestEqual(TEXT("one pulse fits a short fill"), Short.Num(), 1))
		{
			TestEqual(TEXT("the same distance from the head"), Short[0], 70.f, 1e-4f);
		}
		const TArray<float> Later = FHudEnergyFlow::PulseFronts(1.5f, 0.5f, 100.f, 0.f, 120.f);
		TestEqual(TEXT("Spacing * Rate per second towards the head"), Later[0] - Short[0], 25.f, 1e-4f);
	});

	It("times the head's pulse from the last arrival", [this]()
	{
		TestEqual(TEXT("on the beat"), FHudEnergyFlow::SinceArrival(4.f, 0.5f), 0.f, 1e-5f);
		TestEqual(TEXT("half a beat later"), FHudEnergyFlow::SinceArrival(3.f, 0.5f), 1.f, 1e-5f);
	});

	It("shows the game's words where the game gives them", [this]()
	{
		const UHudSpeedRequirementWidget* Widget = NewObject<UHudSpeedRequirementWidget>();
		FHudSpeedRequirement Requirement = Active(EStage::Judging, 2.34f);
		Requirement.IntroText = FText::FromString(TEXT("Intro"));
		Requirement.TitleText = FText::FromString(TEXT("Title"));
		Requirement.FailedText = FText::FromString(TEXT("Failed"));
		Requirement.AlertFormat = FText::FromString(TEXT("Left {0}"));
		TestEqual(TEXT("intro"), Widget->IntroTextOf(Requirement).ToString(), FString(TEXT("Intro")));
		TestEqual(TEXT("title"), Widget->TitleTextOf(Requirement).ToString(), FString(TEXT("Title")));
		TestEqual(TEXT("failure"), Widget->FailedTextOf(Requirement).ToString(), FString(TEXT("Failed")));
		TestEqual(TEXT("the HUD fills the countdown's seconds"), Widget->AlertTextOf(Requirement, 2.34f).ToString(), FString(TEXT("Left 2.3")));
	});

	It("shows the title of a text only requirement", [this]()
	{
		const UHudSpeedRequirementWidget* Widget = NewObject<UHudSpeedRequirementWidget>();
		FHudSpeedRequirement Requirement = Active(EStage::Judging);
		Requirement.bTextOnly = true;
		Requirement.TitleText = FText::FromString(TEXT("Title"));
		TestEqual(TEXT("title"), Widget->TitleTextOf(Requirement).ToString(), FString(TEXT("Title")));
	});

	It("falls back to its own words and numbers without the game's", [this]()
	{
		const UHudSpeedRequirementWidget* Widget = NewObject<UHudSpeedRequirementWidget>();
		const FHudSpeedRequirement Speed = Active(EStage::Judging, 2.34f);
		TestTrue(TEXT("speed intro names the threshold"), Widget->IntroTextOf(Speed).ToString().Contains(TEXT("75")));
		TestTrue(TEXT("speed title names the threshold"), Widget->TitleTextOf(Speed).ToString().Contains(TEXT("75")));
		TestTrue(TEXT("countdown line, one decimal"), Widget->AlertTextOf(Speed, 2.34f).ToString().Contains(TEXT("2.3")));
		TestFalse(TEXT("speed failure"), Widget->FailedTextOf(Speed).IsEmpty());

		const FHudSpeedRequirement Timed = TimeLimited(EStage::Judging, 12.4f, 30.f);
		TestTrue(TEXT("time intro names the limit"), Widget->IntroTextOf(Timed).ToString().Contains(TEXT("30")));
		TestTrue(TEXT("time title rounds the seconds up"), Widget->TitleTextOf(Timed).ToString().Contains(TEXT("13")));
		TestNotEqual(TEXT("each mode has its own failure text"),
			Widget->FailedTextOf(Timed).ToString(), Widget->FailedTextOf(Speed).ToString());
	});

	It("marks a penalised delivery in the event line", [this]()
	{
		FHudEventLine Line{ TEXT("納品：冷凍便"), 300.f, EHudEventKind::Delivery, 2 };
		Line.PenaltyScale = 0.5f;
		TestEqual(TEXT("penalty after the chain"), FHudFormat::EventLine(Line), FString(TEXT("納品：冷凍便 +300 ×2 (×0.5)")));
		Line.Chain = 1;
		TestEqual(TEXT("penalty without a chain"), FHudFormat::EventLine(Line), FString(TEXT("納品：冷凍便 +300 (×0.5)")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
