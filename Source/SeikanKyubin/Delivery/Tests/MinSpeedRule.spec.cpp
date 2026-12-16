#include "Misc/AutomationTest.h"

#include "Delivery/Orders/MinSpeedRule.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FMinSpeedRuleSpec, "SKKB.Delivery.MinSpeedRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const MinSpeedRule::FParams Params{ 75.f, 3.f, 5.f };
	MinSpeedRule::FState State;

	void ExpectPhase(const TCHAR* What, MinSpeedRule::EPhase Expected)
	{
		TestEqual(What, static_cast<int32>(State.Phase), static_cast<int32>(Expected));
	}

	/** Steps Seconds at SpeedMs in 0.25 s steps, exact in float; true when any step failed the rule. */
	bool Fly(float SpeedMs, float Seconds)
	{
		bool bFailed = false;
		for (int32 Step = 0; Step < FMath::RoundToInt(Seconds * 4.f); ++Step)
		{
			bFailed |= MinSpeedRule::Step(State, SpeedMs, 0.25f, Params);
		}
		return bFailed;
	}

END_DEFINE_SPEC(FMinSpeedRuleSpec)

void FMinSpeedRuleSpec::Define()
{
	BeforeEach([this]()
	{
		State = {};
	});

	It("stays arming for the whole arm delay at any speed", [this]()
	{
		Fly(80.f, 2.75f);
		ExpectPhase(TEXT("still arming over the threshold"), MinSpeedRule::EPhase::Arming);
		Fly(80.f, 0.25f);
		ExpectPhase(TEXT("above once the delay ran out"), MinSpeedRule::EPhase::Above);
	});

	It("arms after the arm delay when the speed never reaches the threshold", [this]()
	{
		Fly(60.f, 3.f);
		ExpectPhase(TEXT("below once the delay ran out"), MinSpeedRule::EPhase::Below);
		TestEqual(TEXT("the grace is full at that moment"), MinSpeedRule::GraceLeftS(State, Params), 5.f, 1e-4f);
	});

	It("fails after the grace under the threshold in a row", [this]()
	{
		Fly(80.f, 3.f);
		TestFalse(TEXT("4.75 s under is not a failure"), Fly(60.f, 4.75f));
		TestEqual(TEXT("0.25 s left"), MinSpeedRule::GraceLeftS(State, Params), 0.25f, 1e-6f);
		TestTrue(TEXT("the 5th second fails"), Fly(60.f, 0.25f));
		ExpectPhase(TEXT("failed"), MinSpeedRule::EPhase::Failed);
		TestEqual(TEXT("no grace left"), MinSpeedRule::GraceLeftS(State, Params), 0.f, 1e-6f);
	});

	It("restarts the grace when the speed is back over the threshold", [this]()
	{
		Fly(80.f, 3.f);
		Fly(60.f, 4.f);
		Fly(80.f, 0.25f);
		ExpectPhase(TEXT("above again"), MinSpeedRule::EPhase::Above);
		TestFalse(TEXT("another 4.75 s under is still fine"), Fly(60.f, 4.75f));
	});

	It("reports the failure once and stays failed at any speed", [this]()
	{
		Fly(80.f, 3.f);
		Fly(60.f, 5.f);
		TestFalse(TEXT("no second failure"), Fly(60.f, 1.f));
		Fly(100.f, 1.f);
		ExpectPhase(TEXT("still failed"), MinSpeedRule::EPhase::Failed);
	});

	It("describes its HUD bar: the threshold, the grace while too slow, with the words from its own formats", [this]()
	{
		UMinSpeedRule* Rule = NewObject<UMinSpeedRule>(GetTransientPackage());
		Rule->Hud.IntroFormat = FText::FromString(TEXT("Keep {0}"));
		Rule->Hud.TitleFormat = FText::FromString(TEXT("Over {0}"));
		Rule->Hud.FailedText = FText::FromString(TEXT("Thawed"));
		Rule->AlertFormat = FText::FromString(TEXT("Left {0}"));
		Rule->Begin();

		FHudSpeedRequirement Requirement = Rule->HudRequirement();
		TestTrue(TEXT("active and arming after the pickup"), Requirement.bActive && Requirement.bArming && !Requirement.bFailed);
		TestEqual(TEXT("threshold"), Requirement.ThresholdSpeed, 75.f);
		TestFalse(TEXT("no time limit"), Requirement.TimeLeftS.IsSet());
		TestEqual(TEXT("intro names the threshold"), Requirement.IntroText.ToString(), FString(TEXT("Keep 75")));
		TestEqual(TEXT("title names the threshold"), Requirement.TitleText.ToString(), FString(TEXT("Over 75")));
		TestEqual(TEXT("failure text"), Requirement.FailedText.ToString(), FString(TEXT("Thawed")));
		TestEqual(TEXT("the HUD fills the countdown line"), Requirement.AlertFormat.ToString(), FString(TEXT("Left {0}")));

		for (int32 Step = 0; Step < 12; ++Step)
		{
			Rule->Sample(80.f, 0.25f);
		}
		Requirement = Rule->HudRequirement();
		TestTrue(TEXT("judging above the threshold: no grace"), !Requirement.bArming && !Requirement.GraceLeftS.IsSet());

		for (int32 Step = 0; Step < 8; ++Step)
		{
			Rule->Sample(60.f, 0.25f);
		}
		TestEqual(TEXT("grace left after 2 s too slow"), Rule->HudRequirement().GraceLeftS.Get(-1.f), 3.f, 1e-4f);

		for (int32 Step = 0; Step < 12; ++Step)
		{
			Rule->Sample(60.f, 0.25f);
		}
		TestTrue(TEXT("failed"), Rule->HudRequirement().bFailed);
		TestTrue(TEXT("the plain rule pickup banner"), Rule->PickupBannerKind() == EHudBannerKind::RulePickup);
	});

	It("keeps the frozen cargo words as its defaults", [this]()
	{
		const UMinSpeedRule* Defaults = GetDefault<UMinSpeedRule>();
		const auto Source = [](const FText& Text) { return FTextInspector::GetSourceString(Text) ? *FTextInspector::GetSourceString(Text) : FString(); };
		TestEqual(TEXT("pickup banner"), Source(Defaults->Hud.PickupBannerText), FString(TEXT("冷凍便 配達開始")));
		TestEqual(TEXT("failed delivery banner"), Source(Defaults->Hud.FailedDeliveryBannerText), FString(TEXT("冷凍便：溶けちゃった！")));
		TestEqual(TEXT("intro"), Source(Defaults->Hud.IntroFormat), FString(TEXT("{0} km/h以上を維持")));
		TestEqual(TEXT("title"), Source(Defaults->Hud.TitleFormat), FString(TEXT("冷凍便：{0} km/h以上を維持")));
		TestEqual(TEXT("failure"), Source(Defaults->Hud.FailedText), FString(TEXT("冷凍便：溶けちゃった！")));
		TestEqual(TEXT("countdown line"), Source(Defaults->AlertFormat), FString(TEXT("残り{0}秒")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
