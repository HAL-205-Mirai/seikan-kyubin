#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHudRoundEndSpec, "FlightHUD.Hud.RoundEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FHudRoundEndState End;

	/** The default tuning, Age seconds after the countdown reached zero. */
	void At(float Age)
	{
		End = FHudRoundEndState();
		End.Update(Age);
	}

END_DEFINE_SPEC(FHudRoundEndSpec)

void FHudRoundEndSpec::Define()
{
	It("shows nothing and keeps the HUD before the round ends", [this]()
	{
		End.Update(TOptional<float>());
		TestFalse(TEXT("not shown"), End.IsShown());
		TestEqual(TEXT("no subtitle"), End.SubtitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("no title"), End.TitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("no message"), End.MessageOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("HUD shown"), End.HudVisibility(), 1.f, 0.001f);
	});

	It("keeps the rest of the HUD hidden after the closing when the game holds it, as the ending view follows", [this]()
	{
		End = FHudRoundEndState();
		End.bHoldHudHidden = true;
		End.Update(0.5f);
		TestEqual(TEXT("fading out as usual"), End.HudVisibility(), 0.875f, 0.001f);
		End.Update(5.5f);
		TestEqual(TEXT("not coming back"), End.HudVisibility(), 0.f, 0.001f);
		End.Update(60.f);
		TestEqual(TEXT("still hidden"), End.HudVisibility(), 0.f, 0.001f);
	});

	It("fades the rest of the HUD out over the first second, easing in", [this]()
	{
		At(0.f);
		TestTrue(TEXT("shown"), End.IsShown());
		TestEqual(TEXT("HUD at the end"), End.HudVisibility(), 1.f, 0.001f);
		At(0.5f);
		TestEqual(TEXT("ease-in cubic halfway"), End.HudVisibility(), 0.875f, 0.001f);
		At(1.f);
		TestEqual(TEXT("HUD hidden"), End.HudVisibility(), 0.f, 0.001f);
		TestEqual(TEXT("no subtitle yet"), End.SubtitleOpacity(), 0.f, 0.001f);
	});

	It("fades the subtitle in from 1 s, easing out", [this]()
	{
		At(1.2f);
		TestEqual(TEXT("cubic ease-out halfway"), End.SubtitleOpacity(), 0.875f, 0.001f);
		At(1.4f);
		TestEqual(TEXT("subtitle in"), End.SubtitleOpacity(), 1.f, 0.001f);
	});

	It("slams the title in from 1.2 s with the delivery banner's motion", [this]()
	{
		At(1.2f);
		TestEqual(TEXT("scale at the slam start"), End.TitleScale(), 3.f, 0.001f);
		TestEqual(TEXT("invisible at the slam start"), End.TitleOpacity(), 0.f, 0.001f);
		At(1.3f);
		TestEqual(TEXT("ease-in cubic at half the slam"), End.TitleScale(), 2.75f, 0.001f);
		TestEqual(TEXT("a quarter visible at half the slam"), End.TitleOpacity(), 0.25f, 0.001f);
		TestTrue(TEXT("the nearest trail copy is larger"), End.TitleTrailScale(1) > End.TitleScale());
		TestEqual(TEXT("nearest trail copy opacity"), End.TitleTrailOpacity(1), 0.075f, 0.001f);
		// 1.4f - 1.2f is a hair under the 0.2 s slam in float, so the landing is sampled just after it.
		At(1.401f);
		TestEqual(TEXT("landed"), End.TitleScale(), 1.f, 0.001f);
		TestEqual(TEXT("solid"), End.TitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("no trail once landed"), End.TitleTrailOpacity(1), 0.f, 0.001f);
		At(1.41f);
		const FVector2f Shake = End.TitleShakeOffset();
		TestFalse(TEXT("shakes as it lands"), Shake.IsNearlyZero());
		TestTrue(TEXT("within the delivery amplitude"), FMath::Abs(Shake.X) <= 4.f && FMath::Abs(Shake.Y) <= 4.f);
	});

	It("fades the message in from 2 s", [this]()
	{
		At(1.99f);
		TestEqual(TEXT("no message yet"), End.MessageOpacity(), 0.f, 0.001f);
		At(2.25f);
		TestEqual(TEXT("message halfway, eased out"), End.MessageOpacity(), 0.875f, 0.001f);
		At(2.5f);
		TestEqual(TEXT("message in"), End.MessageOpacity(), 1.f, 0.001f);
	});

	It("holds everything to 4 s and fades it all out by 5 s", [this]()
	{
		At(3.99f);
		TestEqual(TEXT("subtitle held"), End.SubtitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("title held"), End.TitleOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("message held"), End.MessageOpacity(), 1.f, 0.001f);
		TestEqual(TEXT("HUD still hidden"), End.HudVisibility(), 0.f, 0.001f);
		At(4.5f);
		TestEqual(TEXT("subtitle fading, ease-in cubic"), End.SubtitleOpacity(), 0.875f, 0.001f);
		TestEqual(TEXT("title fading with it"), End.TitleOpacity(), 0.875f, 0.001f);
		TestEqual(TEXT("message fading with it"), End.MessageOpacity(), 0.875f, 0.001f);
		At(5.f);
		TestFalse(TEXT("over"), End.IsShown());
		TestEqual(TEXT("title gone"), End.TitleOpacity(), 0.f, 0.001f);
		TestEqual(TEXT("message gone"), End.MessageOpacity(), 0.f, 0.001f);
	});

	It("brings the rest of the HUD back over 1 s from 5 s", [this]()
	{
		At(4.99f);
		TestEqual(TEXT("hidden until 5 s"), End.HudVisibility(), 0.f, 0.001f);
		At(5.5f);
		TestEqual(TEXT("halfway, eased out"), End.HudVisibility(), 0.875f, 0.001f);
		At(6.f);
		TestEqual(TEXT("shown"), End.HudVisibility(), 1.f, 0.001f);
		At(60.f);
		TestEqual(TEXT("stays shown"), End.HudVisibility(), 1.f, 0.001f);
	});
}

#endif
