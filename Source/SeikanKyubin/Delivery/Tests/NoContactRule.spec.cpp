#include "Misc/AutomationTest.h"

#include "Delivery/Orders/NoContactRule.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FNoContactRuleSpec, "SKKB.Delivery.NoContactRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UNoContactRule* Rule = nullptr;

	/** Steps Seconds in 0.25 s steps, exact in float; true when any step failed the rule. */
	bool Fly(float Seconds)
	{
		bool bFailed = false;
		for (int32 Step = 0; Step < FMath::RoundToInt(Seconds * 4.f); ++Step)
		{
			bFailed |= Rule->Sample(0.f, 0.25f);
		}
		return bFailed;
	}

END_DEFINE_SPEC(FNoContactRuleSpec)

void FNoContactRuleSpec::Define()
{
	BeforeEach([this]()
	{
		Rule = NewObject<UNoContactRule>(GetTransientPackage());
		Rule->ArmDelaySeconds = 3.f;
		Rule->Begin();
	});

	AfterEach([this]()
	{
		Rule = nullptr;
	});

	It("ignores a contact during the arm delay and does not remember it", [this]()
	{
		Fly(1.f);
		Rule->NotifyContact();
		TestFalse(TEXT("the sample after the contact does not fail"), Fly(0.25f));
		TestFalse(TEXT("nothing is remembered once the delay has passed"), Fly(10.f));
		TestFalse(TEXT("not failed"), Rule->HasFailed());
	});

	It("fails on the next sample after a contact once armed, and only once", [this]()
	{
		Fly(3.f);
		Rule->NotifyContact();
		TestFalse(TEXT("not failed before the next sample"), Rule->HasFailed());
		TestTrue(TEXT("the next sample fails"), Rule->Sample(0.f, 0.25f));
		TestTrue(TEXT("failed"), Rule->HasFailed());
		Rule->NotifyContact();
		TestFalse(TEXT("no second failure"), Fly(2.f));
		TestTrue(TEXT("still failed"), Rule->HasFailed());
	});

	It("never fails without a contact", [this]()
	{
		TestFalse(TEXT("no failure"), Fly(120.f));
		TestFalse(TEXT("not failed"), Rule->HasFailed());
	});

	It("starts over on Begin after a failure", [this]()
	{
		Fly(3.f);
		Rule->NotifyContact();
		Fly(0.25f);
		TestTrue(TEXT("failed"), Rule->HasFailed());
		Rule->Begin();
		TestFalse(TEXT("not failed"), Rule->HasFailed());
		TestTrue(TEXT("arming again"), Rule->IsArming());
		Rule->NotifyContact();
		TestFalse(TEXT("a contact while arming again does not fail"), Fly(5.f));
	});

	It("describes its HUD: text only, arming then judging then failed", [this]()
	{
		Rule->Hud.IntroFormat = FText::FromString(TEXT("Intro"));
		Rule->Hud.TitleFormat = FText::FromString(TEXT("Title"));
		Rule->Hud.FailedText = FText::FromString(TEXT("Spilled"));

		FHudSpeedRequirement Requirement = Rule->HudRequirement();
		TestTrue(TEXT("active, text only, arming"), Requirement.bActive && Requirement.bTextOnly && Requirement.bArming);
		TestFalse(TEXT("not failed"), Requirement.bFailed);
		TestTrue(TEXT("no grace and no time left"), !Requirement.GraceLeftS.IsSet() && !Requirement.TimeLeftS.IsSet());
		TestEqual(TEXT("intro"), Requirement.IntroText.ToString(), FString(TEXT("Intro")));
		TestEqual(TEXT("title"), Requirement.TitleText.ToString(), FString(TEXT("Title")));
		TestEqual(TEXT("failure text"), Requirement.FailedText.ToString(), FString(TEXT("Spilled")));

		Fly(3.f);
		TestFalse(TEXT("judging after the delay"), Rule->HudRequirement().bArming);

		Rule->NotifyContact();
		Fly(0.25f);
		Requirement = Rule->HudRequirement();
		TestTrue(TEXT("failed"), Requirement.bFailed);
		TestFalse(TEXT("not arming once failed"), Requirement.bArming);
	});

	It("keeps the gourmet words as its defaults and the rule pickup banner", [this]()
	{
		const UNoContactRule* Defaults = GetDefault<UNoContactRule>();
		const auto Source = [](const FText& Text) { return FTextInspector::GetSourceString(Text) ? *FTextInspector::GetSourceString(Text) : FString(); };
		TestEqual(TEXT("pickup banner"), Source(Defaults->Hud.PickupBannerText), FString(TEXT("グルメ便開始")));
		TestEqual(TEXT("failed delivery banner"), Source(Defaults->Hud.FailedDeliveryBannerText), FString(TEXT("納品：こぼれちゃった")));
		TestEqual(TEXT("intro"), Source(Defaults->Hud.IntroFormat), FString(TEXT("衝突厳禁")));
		TestEqual(TEXT("title"), Source(Defaults->Hud.TitleFormat), FString(TEXT("ぶつからずに届けよう！")));
		TestEqual(TEXT("failure"), Source(Defaults->Hud.FailedText), FString(TEXT("グルメ便：こぼれちゃった！")));
		TestTrue(TEXT("banner kind"), Defaults->PickupBannerKind() == EHudBannerKind::RulePickup);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
