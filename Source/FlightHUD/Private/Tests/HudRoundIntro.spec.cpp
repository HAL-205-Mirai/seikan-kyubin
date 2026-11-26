#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHudRoundIntroSpec, "FlightHUD.Hud.RoundIntro",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FHudRoundIntroState Intro;

	/** The default tuning, a 5 s opening, at Age. */
	void At(float Age)
	{
		Intro = FHudRoundIntroState();
		Intro.Update(Age, 5.f);
	}

END_DEFINE_SPEC(FHudRoundIntroSpec)

void FHudRoundIntroSpec::Define()
{
	It("shows nothing and reveals the HUD when the round has no opening", [this]()
	{
		Intro.Update(TOptional<float>(), 0.f);
		TestFalse(TEXT("not shown"), Intro.IsShown());
		TestEqual(TEXT("no subtitle"), Intro.SubtitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("no title"), Intro.TitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("HUD shown"), Intro.HudReveal(), 1.f, 0.001f);
	});

	It("fades the subtitle in first, easing out", [this]()
	{
		At(0.f);
		TestTrue(TEXT("shown"), Intro.IsShown());
		TestEqual(TEXT("subtitle at the start"), Intro.SubtitleOpacity(), 0.f, 0.001f);
		At(0.2f);
		TestEqual(TEXT("cubic ease-out halfway"), Intro.SubtitleOpacity(), 0.875f, 0.001f);
		At(0.4f);
		TestEqual(TEXT("subtitle in"), Intro.SubtitleOpacity(), 1.f, 0.001f);
	});

	It("slams the title in from 0.2 s with the delivery banner's motion", [this]()
	{
		At(0.2f);
		TestEqual(TEXT("scale at the slam start"), Intro.TitleScale(), 3.f, 0.001f);
		TestEqual(TEXT("invisible at the slam start"), Intro.TitleOpacity(), 0.f, 0.001f);
		At(0.3f);
		TestEqual(TEXT("ease-in cubic at half the slam"), Intro.TitleScale(), 2.75f, 0.001f);
		TestEqual(TEXT("a quarter visible at half the slam"), Intro.TitleOpacity(), 0.25f, 0.001f);
		TestTrue(TEXT("the nearest trail copy is larger"), Intro.TitleTrailScale(1) > Intro.TitleScale());
		TestEqual(TEXT("nearest trail copy opacity"), Intro.TitleTrailOpacity(1), 0.075f, 0.001f);
		At(0.4f);
		TestEqual(TEXT("landed"), Intro.TitleScale(), 1.f, 0.001f);
		TestEqual(TEXT("solid"), Intro.TitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("no trail once landed"), Intro.TitleTrailOpacity(1), 0.f, 0.001f);
		At(0.41f);
		const FVector2f Shake = Intro.TitleShakeOffset();
		TestFalse(TEXT("shakes as it lands"), Shake.IsNearlyZero());
		TestTrue(TEXT("within the delivery amplitude"), FMath::Abs(Shake.X) <= 4.f && FMath::Abs(Shake.Y) <= 4.f);
	});

	It("fades the time limit line in from 1 s and the hint from 1.2 s", [this]()
	{
		At(0.99f);
		TestEqual(TEXT("no time limit yet"), Intro.InfoOpacity(), 0.f, 0.001f);
		At(1.2f);
		TestEqual(TEXT("no hint yet"), Intro.HintOpacity(), 0.f, 0.001f);
		At(1.45f);
		TestEqual(TEXT("hint halfway, eased out"), Intro.HintOpacity(), 0.875f, 0.001f);
		At(1.7f);
		TestEqual(TEXT("time limit in"), Intro.InfoOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("hint in"), Intro.HintOpacity(), 1.f, 0.001f);
	});

	It("holds everything to 4 s and fades it all out by the opening's end", [this]()
	{
		At(3.99f);
		TestEqual(TEXT("subtitle held"), Intro.SubtitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("title held"), Intro.TitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("time limit held"), Intro.InfoOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("hint held"), Intro.HintOpacity(), 1.f, 0.001f);
		At(4.5f);
		TestEqual(TEXT("subtitle fading, ease-in cubic"), Intro.SubtitleOpacity(), 0.875f, 0.001f);
		TestEqual(TEXT("title fading with it"), Intro.TitleOpacity(), 0.875f, 0.001f);
		TestEqual(TEXT("hint fading with it"), Intro.HintOpacity(), 0.875f, 0.001f);
		At(5.f);
		TestFalse(TEXT("over"), Intro.IsShown());
		TestEqual(TEXT("title gone"), Intro.TitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("time limit gone"), Intro.InfoOpacity(), 0.f, 0.001f);
	});

	It("hides the rest of the HUD through the opening and eases it in over 1 s after", [this]()
	{
		At(0.f);
		TestEqual(TEXT("hidden at the start"), Intro.HudReveal(), 0.f, 0.001f);
		At(4.99f);
		TestEqual(TEXT("hidden at the end"), Intro.HudReveal(), 0.f, 0.001f);
		At(5.5f);
		TestEqual(TEXT("halfway, eased out"), Intro.HudReveal(), 0.875f, 0.001f);
		At(6.f);
		TestEqual(TEXT("shown"), Intro.HudReveal(), 1.f, 0.001f);
		At(60.f);
		TestEqual(TEXT("stays shown"), Intro.HudReveal(), 1.f, 0.001f);
	});

	It("hides the rest of the HUD while the round waits to begin", [this]()
	{
		Intro.bRoundWaiting = true;
		Intro.Update(TOptional<float>(), 0.f);
		TestFalse(TEXT("no opening shown"), Intro.IsShown());
		TestEqual(TEXT("HUD hidden"), Intro.HudReveal(), 0.f, 0.001f);
	});

	It("writes the time limit in minutes, and seconds when they are not whole", [this]()
	{
		TestEqual(TEXT("60 s"), FHudFormat::TimeLimit(60.f), FString(TEXT("1分")));
		TestEqual(TEXT("180 s"), FHudFormat::TimeLimit(180.f), FString(TEXT("3分")));
		TestEqual(TEXT("90 s"), FHudFormat::TimeLimit(90.f), FString(TEXT("1分30秒")));
		TestEqual(TEXT("65 s"), FHudFormat::TimeLimit(65.f), FString(TEXT("1分05秒")));
		TestEqual(TEXT("45 s"), FHudFormat::TimeLimit(45.f), FString(TEXT("45秒")));
		TestEqual(TEXT("to the nearest second"), FHudFormat::TimeLimit(134.6f), FString(TEXT("2分15秒")));
	});
}

#endif
