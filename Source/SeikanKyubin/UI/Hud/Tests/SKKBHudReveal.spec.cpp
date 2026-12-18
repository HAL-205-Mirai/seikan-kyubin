#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudReveal.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudRevealSpec, "SKKB.Hud.Reveal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FSKKBHudRoundPhase Phase;
	FSKKBHudRevealTuning Tuning;

	void ExpectReveal(const TCHAR* What, float Expected)
	{
		TestEqual(What, SKKBHudReveal::At(Phase, Tuning), Expected, 0.001f);
	}
END_DEFINE_SPEC(FSKKBHudRevealSpec)

void FSKKBHudRevealSpec::Define()
{
	BeforeEach([this]()
	{
		Phase = FSKKBHudRoundPhase();
		Tuning = FSKKBHudRevealTuning();
	});

	It("shows the HUD in a round without an opening", [this]()
	{
		ExpectReveal(TEXT("running"), 1.f);
	});

	It("hides the HUD while the round waits to begin", [this]()
	{
		Phase.bWaiting = true;
		ExpectReveal(TEXT("waiting"), 0.f);
	});

	It("hides the HUD through the opening and eases it in over 1 s after", [this]()
	{
		Phase.IntroDurationS = 5.f;
		Phase.IntroAgeS = 0.f;
		ExpectReveal(TEXT("start"), 0.f);
		Phase.IntroAgeS = 4.99f;
		ExpectReveal(TEXT("end of the opening"), 0.f);
		Phase.IntroAgeS = 5.5f;
		ExpectReveal(TEXT("halfway, eased out"), 0.875f);
		Phase.IntroAgeS = 60.f;
		ExpectReveal(TEXT("stays shown"), 1.f);
	});

	It("fades the HUD out over 1 s from the round's end and brings it back from 5 s", [this]()
	{
		Phase.EndAgeS = 0.f;
		ExpectReveal(TEXT("at the end"), 1.f);
		Phase.EndAgeS = 0.5f;
		ExpectReveal(TEXT("halfway, eased in"), 0.875f);
		Phase.EndAgeS = 1.f;
		ExpectReveal(TEXT("hidden"), 0.f);
		Phase.EndAgeS = 5.5f;
		ExpectReveal(TEXT("coming back"), 0.875f);
		Phase.EndAgeS = 6.f;
		ExpectReveal(TEXT("back"), 1.f);
	});

	It("keeps the HUD hidden after the round's end when the ending view follows", [this]()
	{
		Phase.bEndingViewFollows = true;
		Phase.EndAgeS = 0.5f;
		ExpectReveal(TEXT("still fades out"), 0.875f);
		Phase.EndAgeS = 6.f;
		ExpectReveal(TEXT("does not come back"), 0.f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
