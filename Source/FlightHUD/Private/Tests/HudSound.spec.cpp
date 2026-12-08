#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHudSoundSpec, "FlightHUD.Hud.Sound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float Step = 0.05f;

	/** Ages the title in steps and returns the age of every Update on which Question was true. */
	template <typename StateType, typename QuestionType>
	TArray<float> AgesWhere(StateType& State, float FirstAge, float LastAgeToFeed, QuestionType Question)
	{
		TArray<float> Ages;
		for (float Age = FirstAge; Age <= LastAgeToFeed + KINDA_SMALL_NUMBER; Age += Step)
		{
			State.Update(TOptional<float>(Age));
			if (Question(State))
			{
				Ages.Add(Age);
			}
		}
		return Ages;
	}

	TArray<float> IntroAgesWhere(FHudRoundIntroState& Intro, float FirstAge, bool bLanded)
	{
		TArray<float> Ages;
		for (float Age = FirstAge; Age <= 2.f; Age += Step)
		{
			Intro.Update(TOptional<float>(Age), 5.f);
			if (bLanded ? Intro.HasTitleSlamJustLanded() : Intro.HasTitleSlamJustStarted())
			{
				Ages.Add(Age);
			}
		}
		return Ages;
	}

	void TestOnce(const TCHAR* What, const TArray<float>& Ages, float Time)
	{
		if (TestEqual(What, Ages.Num(), 1))
		{
			TestTrue(*FString::Printf(TEXT("%s at the right Update"), What), Ages[0] >= Time && Ages[0] < Time + Step + KINDA_SMALL_NUMBER);
		}
	}

END_DEFINE_SPEC(FHudSoundSpec)

void FHudSoundSpec::Define()
{
	It("requests the round intro title's slam start and land once each", [this]()
	{
		FHudRoundIntroState Intro;
		TestOnce(TEXT("start"), IntroAgesWhere(Intro, 0.f, false), Intro.Tuning.TitleStart);
		Intro = FHudRoundIntroState();
		TestOnce(TEXT("land"), IntroAgesWhere(Intro, 0.f, true), Intro.Tuning.TitleStart + Intro.Slam.SlamTime);
	});

	It("requests nothing for a round intro that is first seen late or has no age", [this]()
	{
		FHudRoundIntroState Intro;
		const float LateAge = Intro.Tuning.TitleStart + Intro.Slam.SlamTime + 0.3f;
		TestEqual(TEXT("late start"), IntroAgesWhere(Intro, LateAge, false).Num(), 0);
		Intro = FHudRoundIntroState();
		TestEqual(TEXT("late land"), IntroAgesWhere(Intro, LateAge, true).Num(), 0);

		Intro = FHudRoundIntroState();
		Intro.Update(TOptional<float>(Intro.Tuning.TitleStart + 0.1f), 5.f);
		Intro.Update(TOptional<float>(), 5.f);
		TestFalse(TEXT("no age, start"), Intro.HasTitleSlamJustStarted());
		TestFalse(TEXT("no age, land"), Intro.HasTitleSlamJustLanded());
	});

	It("does not repeat a request when the HUD reset and a new opening begins", [this]()
	{
		FHudRoundIntroState Intro;
		Intro.Update(TOptional<float>(1.f), 5.f);
		Intro.Update(TOptional<float>(), 5.f);
		Intro.Update(TOptional<float>(0.f), 5.f);
		TestFalse(TEXT("nothing at the new opening's first tick"), Intro.HasTitleSlamJustLanded() || Intro.HasTitleSlamJustStarted());
	});

	It("requests the round end title's slam start and land once each", [this]()
	{
		FHudRoundEndState End;
		TestOnce(TEXT("start"), AgesWhere(End, 0.f, 3.f, [](const FHudRoundEndState& State) { return State.HasTitleSlamJustStarted(); }), End.Tuning.TitleStart);
		End = FHudRoundEndState();
		TestOnce(TEXT("land"), AgesWhere(End, 0.f, 3.f, [](const FHudRoundEndState& State) { return State.HasTitleSlamJustLanded(); }), End.Tuning.TitleStart + End.Slam.SlamTime);

		End = FHudRoundEndState();
		const float LateAge = End.Tuning.TitleStart + End.Slam.SlamTime + 0.3f;
		const TArray<float> Late = AgesWhere(End, LateAge, 3.f, [](const FHudRoundEndState& State) { return State.HasTitleSlamJustStarted() || State.HasTitleSlamJustLanded(); });
		TestEqual(TEXT("late start requests nothing"), Late.Num(), 0);
	});

	It("requests the banner's slam start on the first Update after Show and the land at SlamTime", [this]()
	{
		FHudBannerState Banner;
		Banner.Show(EHudBannerKind::Delivery);
		TestFalse(TEXT("not before an Update"), Banner.HasSlamJustStarted());

		Banner.Update(0.05f);
		TestTrue(TEXT("start on the first Update"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("no land yet"), Banner.HasSlamJustLanded());

		Banner.Update(0.05f);
		TestFalse(TEXT("no second start"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("no land yet"), Banner.HasSlamJustLanded());

		Banner.Update(0.11f);
		TestTrue(TEXT("land once the age reaches SlamTime"), Banner.HasSlamJustLanded());

		Banner.Update(0.05f);
		TestFalse(TEXT("no second land"), Banner.HasSlamJustLanded());
		TestFalse(TEXT("no start after"), Banner.HasSlamJustStarted());
	});

	It("requests start and land on one Update when Dt covers the whole slam", [this]()
	{
		FHudBannerState Banner;
		Banner.Show(EHudBannerKind::Delivery);
		Banner.Update(Banner.Tuning.SlamTime + 0.1f);
		TestTrue(TEXT("start"), Banner.HasSlamJustStarted());
		TestTrue(TEXT("land"), Banner.HasSlamJustLanded());
	});

	It("never lands a banner that was replaced before it landed", [this]()
	{
		FHudBannerState Banner;
		Banner.Show(EHudBannerKind::Pickup);
		Banner.Update(0.15f);
		Banner.Show(EHudBannerKind::Delivery);
		Banner.Update(0.1f);
		TestTrue(TEXT("the new one starts"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("the old one does not land"), Banner.HasSlamJustLanded());
		Banner.Update(0.15f);
		TestTrue(TEXT("the new one lands"), Banner.HasSlamJustLanded());
	});

	It("gives the perfect delivery its own sounds and every other kind the banner's", [this]()
	{
		FHudBannerState Banner;
		Banner.Show(EHudBannerKind::PerfectDelivery);
		TestTrue(TEXT("start"), Banner.SlamStartSound() == EHudSound::PerfectDeliveryBannerSlamStart);
		TestTrue(TEXT("land"), Banner.SlamLandSound() == EHudSound::PerfectDeliveryBannerSlamLand);

		Banner.Show(EHudBannerKind::Delivery);
		TestTrue(TEXT("delivery start"), Banner.SlamStartSound() == EHudSound::BannerSlamStart);
		TestTrue(TEXT("delivery land"), Banner.SlamLandSound() == EHudSound::BannerSlamLand);
	});

	It("requests nothing from a banner that was reset or never shown", [this]()
	{
		FHudBannerState Banner;
		Banner.Update(0.1f);
		TestFalse(TEXT("never shown, start"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("never shown, land"), Banner.HasSlamJustLanded());

		Banner.Show(EHudBannerKind::Delivery);
		Banner.Update(0.3f);
		Banner.Reset();
		TestFalse(TEXT("reset, start"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("reset, land"), Banner.HasSlamJustLanded());
		Banner.Update(0.1f);
		TestFalse(TEXT("after reset, start"), Banner.HasSlamJustStarted());
		TestFalse(TEXT("after reset, land"), Banner.HasSlamJustLanded());
	});

	It("requests the settle ghost's land on the one Update that reaches GhostLife", [this]()
	{
		FHudComboState Combo;
		Combo.Settle(1000.f, false);
		int32 Landings = 0;
		float LandedAt = 0.f;
		float Elapsed = 0.f;
		for (int32 Tick = 0; Tick < 40; ++Tick)
		{
			Combo.Update(Step, 0.f, 0.f, 1.f);
			Elapsed += Step;
			if (Combo.HasSettleGhostJustLanded())
			{
				++Landings;
				LandedAt = Elapsed;
			}
		}
		TestEqual(TEXT("one landing"), Landings, 1);
		TestTrue(TEXT("at GhostLife"), LandedAt >= Combo.Tuning.GhostLife && LandedAt < Combo.Tuning.GhostLife + Step + KINDA_SMALL_NUMBER);
	});

	It("requests no ghost land after a Reset or when no ghost was up", [this]()
	{
		FHudComboState Combo;
		Combo.Update(5.f, 0.f, 0.f, 1.f);
		TestFalse(TEXT("no ghost"), Combo.HasSettleGhostJustLanded());

		Combo.Settle(1000.f, false);
		Combo.Update(0.1f, 0.f, 0.f, 1.f);
		Combo.Reset();
		bool bLanded = Combo.HasSettleGhostJustLanded();
		for (int32 Tick = 0; Tick < 40; ++Tick)
		{
			Combo.Update(Step, 0.f, 0.f, 1.f);
			bLanded |= Combo.HasSettleGhostJustLanded();
		}
		TestFalse(TEXT("never lands"), bLanded);
	});
}

#endif
