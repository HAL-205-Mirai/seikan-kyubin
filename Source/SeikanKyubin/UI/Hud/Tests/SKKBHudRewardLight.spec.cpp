#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudRewardLight.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HudRewardLightSpec
{
	constexpr float Frame = 1.f / 60.f;
	constexpr float FarFlash = UE_BIG_NUMBER;
}

BEGIN_DEFINE_SPEC(FSKKBHudRewardLightSpec, "SKKB.Hud.RewardLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FSKKBHudRewardLightTuning Tuning;

	FSKKBHudRewardLightLook FlashLook(float SinceFlashS) const
	{
		return SKKBHudRewardLight::LookAt(2.f, 0.f, SinceFlashS, Tuning);
	}

END_DEFINE_SPEC(FSKKBHudRewardLightSpec)

void FSKKBHudRewardLightSpec::Define()
{
	using namespace HudRewardLightSpec;

	It("signals the first flash once after the orb arrives", [this]()
	{
		FSKKBHudRewardLight Light;
		Light.Start();
		TestFalse(TEXT("waiting"), Light.Advance(Tuning.FadeInS, FarFlash, Tuning));
		TestTrue(TEXT("arrived"), Light.Advance(Frame, 0.f, Tuning));
		TestFalse(TEXT("already flashing"), Light.Advance(Frame, 0.f, Tuning));
	});

	Describe("LookAt", [this]()
	{
		It("starts dark at the gain and keeps the old level", [this]()
		{
			const FSKKBHudRewardLightLook Look = SKKBHudRewardLight::LookAt(0.f, FarFlash, {}, Tuning);
			TestEqual(TEXT("light"), Look.Light, 0.f);
			TestEqual(TEXT("fade in"), Look.FadeIn, 0.f);
			TestEqual(TEXT("scale"), Look.Scale, 1.f);
			TestFalse(TEXT("old level"), Look.bShowNewLevel);
		});

		It("swells during the fade and holds at HoldFrom after it", [this]()
		{
			const FSKKBHudRewardLightLook Middle = SKKBHudRewardLight::LookAt(Tuning.FadeInS * 0.5f, FarFlash, {}, Tuning);
			TestEqual(TEXT("swell"), Middle.Scale, Tuning.FadeScale, 1e-4f);
			const FSKKBHudRewardLightLook Done = SKKBHudRewardLight::LookAt(Tuning.FadeInS, FarFlash, {}, Tuning);
			TestEqual(TEXT("held light"), Done.Light, Tuning.HoldFrom, 1e-4f);
			TestEqual(TEXT("faded in"), Done.FadeIn, 1.f, 1e-4f);
			TestEqual(TEXT("back to 1"), Done.Scale, 1.f, 1e-4f);
		});

		It("charges more as the flash comes closer", [this]()
		{
			const FSKKBHudRewardLightLook Far = SKKBHudRewardLight::LookAt(1.f, FarFlash, {}, Tuning);
			const FSKKBHudRewardLightLook Near = SKKBHudRewardLight::LookAt(1.f, 0.2f, {}, Tuning);
			TestTrue(TEXT("charged"), Near.Light > Far.Light);
			TestTrue(TEXT("under the top"), Near.Light <= Tuning.HoldTo + Tuning.PulseAmount);
		});

		It("flashes white at flash 1 with the new level punched", [this]()
		{
			const FSKKBHudRewardLightLook Look = FlashLook(0.f);
			TestEqual(TEXT("light"), Look.Light, 1.f);
			TestEqual(TEXT("white"), Look.White, 1.f);
			TestEqual(TEXT("scale"), Look.Scale, Tuning.Flash1Scale);
			TestTrue(TEXT("new level"), Look.bShowNewLevel);
			TestEqual(TEXT("level punch"), Look.LevelScale, Tuning.LevelPunch, 1e-4f);
		});

		It("goes dark between the flashes", [this]()
		{
			const FSKKBHudRewardLightLook Look = FlashLook(Tuning.Flash1S + Frame);
			TestEqual(TEXT("light"), Look.Light, 0.f);
			TestEqual(TEXT("ink"), Look.Ink, Tuning.DarkInk);
			TestEqual(TEXT("scale"), Look.Scale, 1.f);
		});

		It("flashes again larger at flash 2 with the ring and the star", [this]()
		{
			const FSKKBHudRewardLightLook Look = FlashLook(Tuning.GetFlash2StartS() + Frame);
			TestEqual(TEXT("light"), Look.Light, 1.f);
			TestEqual(TEXT("scale"), Look.Scale, Tuning.Flash2Scale);
			TestTrue(TEXT("ring out"), Look.RingScale > 1.f && Look.RingOpacity > 0.5f);
			TestTrue(TEXT("star"), Look.StarScale > 0.f);
		});

		It("settles to the plain slot at the end", [this]()
		{
			const FSKKBHudRewardLightLook Look = FlashLook(Tuning.GetFlashEndS());
			TestEqual(TEXT("light"), Look.Light, 0.f);
			TestEqual(TEXT("scale"), Look.Scale, 1.f, 1e-4f);
			TestEqual(TEXT("level scale"), Look.LevelScale, 1.f, 1e-4f);
			TestEqual(TEXT("ring"), Look.RingOpacity, 0.f);
			TestEqual(TEXT("star"), Look.StarScale, 0.f);
		});
	});

	Describe("FSKKBHudRewardLight", [this]()
	{
		It("waits for the fade and for the reward effect, flashes, then ends", [this]()
		{
			FSKKBHudRewardLight Light;
			TestFalse(TEXT("idle"), Light.IsActive());
			Light.Start();
			Light.Advance(Tuning.FadeInS * 0.5f, -1.f, Tuning);
			TestTrue(TEXT("fade first"), Light.IsWaitingForFlash());
			Light.Advance(Tuning.FadeInS, 0.5f, Tuning);
			TestTrue(TEXT("effect still playing"), Light.IsWaitingForFlash());
			Light.Advance(Frame, 0.f, Tuning);
			TestFalse(TEXT("flashing"), Light.IsWaitingForFlash());
			TestEqual(TEXT("flash 1"), Light.GetLook(Tuning).White, 1.f);
			Light.Advance(Tuning.GetFlashEndS() + Frame, 0.f, Tuning);
			TestFalse(TEXT("over"), Light.IsActive());
		});
	});

	Describe("SKKBHudRewardMote", [this]()
	{
		It("runs from the start to the end over an arc above the straight line", [this]()
		{
			const FVector2D Start(600.0, 400.0);
			const FVector2D End(1200.0, 60.0);
			TestTrue(TEXT("start"), SKKBHudRewardMote::PointAt(Start, End, 100.f, 0.f).Equals(Start, 1e-3));
			TestTrue(TEXT("end"), SKKBHudRewardMote::PointAt(Start, End, 100.f, 1.f).Equals(End, 1e-3));
			TestTrue(TEXT("above"), SKKBHudRewardMote::PointAt(Start, End, 100.f, 0.5f).Y < (Start.Y + End.Y) * 0.5);
			TestEqual(TEXT("ease middle"), SKKBHudRewardMote::EaseInOutCubic(0.5f), 0.5f, 1e-4f);
		});
	});
}

#endif
