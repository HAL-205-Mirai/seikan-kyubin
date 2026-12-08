#include "Misc/AutomationTest.h"

#include "Audio/SKKBBgmComponent.h"
#include "Audio/SKKBBgmProfile.h"
#include "Audio/Tests/SKKBBgmProfileTestGuard.h"
#include "Sound/SoundWave.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBBgmSpec, "SKKB.Bgm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FSKKBBgmProfileTestGuard> Guard;
	TObjectPtr<USKKBBgmComponent> Bgm;
	TObjectPtr<USoundBase> Title;
	TObjectPtr<USoundBase> Gameplay;
END_DEFINE_SPEC(FSKKBBgmSpec)

void FSKKBBgmSpec::Define()
{
	BeforeEach([this]()
	{
		Guard = MakeUnique<FSKKBBgmProfileTestGuard>();
		Title = NewObject<USoundWave>(GetTransientPackage());
		Gameplay = NewObject<USoundWave>(GetTransientPackage());
		Guard->Profile->ViewMusic.Add(TEXT("main"), FSKKBBgmTrack{Title});
		Guard->Profile->ViewMusic.Add(TEXT("pregame"), FSKKBBgmTrack{Title});
		Guard->Profile->ViewMusic.Add(TEXT("gameplay"), FSKKBBgmTrack{Gameplay});
		Bgm = NewObject<USKKBBgmComponent>(GetTransientPackage());
	});

	AfterEach([this]()
	{
		Bgm = nullptr;
		Guard.Reset();
	});

	Describe("view lookup", [this]()
	{
		It("returns the sound mapped to the view", [this]()
		{
			Bgm->SetView(TEXT("gameplay"));
			TestTrue(TEXT("gameplay"), Bgm->GetViewMusic() == Gameplay);
			Bgm->SetView(TEXT("main"));
			TestTrue(TEXT("main"), Bgm->GetViewMusic() == Title);
		});

		It("keeps the sound when two views share it", [this]()
		{
			Bgm->SetView(TEXT("main"));
			Bgm->SetView(TEXT("pregame"));
			TestTrue(TEXT("same sound"), Bgm->GetViewMusic() == Title);
		});

		It("is silent for an unknown view", [this]()
		{
			Bgm->SetView(TEXT("main"));
			Bgm->SetView(TEXT("nowhere"));
			TestNull(TEXT("unknown view"), Bgm->GetViewMusic());
		});

		It("is silent for a track without a sound", [this]()
		{
			Guard->Profile->ViewMusic.Add(TEXT("empty"), FSKKBBgmTrack());
			Bgm->SetView(TEXT("empty"));
			TestNull(TEXT("empty track"), Bgm->GetViewMusic());
		});

		It("is silent without a profile", [this]()
		{
			TGuardValue<TSoftObjectPtr<USKKBBgmProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->BgmProfile, nullptr);
			Bgm->SetView(TEXT("gameplay"));
			TestNull(TEXT("no profile"), Bgm->GetViewMusic());
		});
	});

	Describe("pause", [this]()
	{
		It("changes nothing while the switch is off", [this]()
		{
			Bgm->SetView(TEXT("gameplay"));
			Bgm->SetGamePaused(true);
			TestFalse(TEXT("pause music"), Bgm->IsPauseMusicActive());
			TestTrue(TEXT("view music"), Bgm->GetViewMusic() == Gameplay);
		});

		It("switches to the pause music and back while the switch is on", [this]()
		{
			Guard->Profile->bSwitchToPauseMusic = true;
			Bgm->SetView(TEXT("gameplay"));
			Bgm->SetGamePaused(true);
			TestTrue(TEXT("pause music on"), Bgm->IsPauseMusicActive());
			TestTrue(TEXT("view music kept"), Bgm->GetViewMusic() == Gameplay);
			Bgm->SetView(TEXT("main"));
			TestTrue(TEXT("view updated while paused"), Bgm->GetViewMusic() == Title);
			Bgm->SetGamePaused(false);
			TestFalse(TEXT("pause music off"), Bgm->IsPauseMusicActive());
		});
	});

	Describe("loop", [this]()
	{
		It("never starts a next pass for a seamless track", [this]()
		{
			const FSKKBBgmTrack Track;
			TestTrue(TEXT("seamless by default"), Track.Loop == ESKKBBgmLoop::Seamless);
			TestFalse(TEXT("at the end"), Track.ShouldStartNextPass(1.f, 100.f));
			TestEqual(TEXT("no overlap"), Track.CrossfadeSecondsFor(100.f), 0.f);
		});

		It("starts the next pass of a crossfade track when only the overlap is left", [this]()
		{
			FSKKBBgmTrack Track;
			Track.Loop = ESKKBBgmLoop::Crossfade;
			Track.LoopCrossfadeSeconds = 2.f;
			TestFalse(TEXT("before the overlap"), Track.ShouldStartNextPass(0.97f, 100.f));
			TestTrue(TEXT("in the overlap"), Track.ShouldStartNextPass(0.985f, 100.f));
		});

		It("uses at most half of the sound for the overlap", [this]()
		{
			FSKKBBgmTrack Track;
			Track.Loop = ESKKBBgmLoop::Crossfade;
			Track.LoopCrossfadeSeconds = 10.f;
			TestEqual(TEXT("overlap"), Track.CrossfadeSecondsFor(4.f), 2.f);
			TestFalse(TEXT("first half"), Track.ShouldStartNextPass(0.4f, 4.f));
			TestTrue(TEXT("second half"), Track.ShouldStartNextPass(0.6f, 4.f));
		});

		It("starts no next pass for a sound without a length", [this]()
		{
			FSKKBBgmTrack Track;
			Track.Loop = ESKKBBgmLoop::Crossfade;
			TestFalse(TEXT("no length"), Track.ShouldStartNextPass(1.f, 0.f));
		});
	});

	Describe("track defaults", [this]()
	{
		It("fades for one second", [this]()
		{
			const FSKKBBgmTrack Track;
			TestTrue(TEXT("fade"), Track.bFade);
			TestEqual(TEXT("fade seconds"), Track.FadeSeconds, 1.f);
		});
	});
}

#endif
