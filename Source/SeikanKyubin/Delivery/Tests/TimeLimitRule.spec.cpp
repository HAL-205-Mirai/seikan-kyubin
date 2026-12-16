#include "Misc/AutomationTest.h"

#include "Delivery/Orders/TimeLimitRule.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FTimeLimitRuleSpec, "SKKB.Delivery.TimeLimitRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UTimeLimitRule* Rule = nullptr;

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

END_DEFINE_SPEC(FTimeLimitRuleSpec)

void FTimeLimitRuleSpec::Define()
{
	BeforeEach([this]()
	{
		Rule = NewObject<UTimeLimitRule>(GetTransientPackage());
		Rule->LimitSeconds = 30.f;
		Rule->ArmDelaySeconds = 3.f;
		Rule->Begin();
	});

	AfterEach([this]()
	{
		Rule = nullptr;
	});

	It("does not count down during the arm delay", [this]()
	{
		Fly(2.75f);
		TestTrue(TEXT("still arming"), Rule->IsArming());
		TestEqual(TEXT("the full limit is left"), Rule->GetTimeLeftS(), 30.f, 1e-4f);
		Fly(0.25f);
		TestFalse(TEXT("armed once the delay ran out"), Rule->IsArming());
		Fly(10.f);
		TestEqual(TEXT("counting down"), Rule->GetTimeLeftS(), 20.f, 1e-4f);
	});

	It("fails after the arm delay plus the limit", [this]()
	{
		TestFalse(TEXT("one step short is not a failure"), Fly(32.75f));
		TestFalse(TEXT("not failed yet"), Rule->HasFailed());
		TestTrue(TEXT("the last step fails"), Fly(0.25f));
		TestTrue(TEXT("failed"), Rule->HasFailed());
	});

	It("reports the failure once", [this]()
	{
		TestTrue(TEXT("fails"), Fly(33.f));
		TestFalse(TEXT("no second failure"), Fly(5.f));
		TestTrue(TEXT("still failed"), Rule->HasFailed());
	});

	It("starts over on Begin after a failure", [this]()
	{
		Fly(33.f);
		Rule->Begin();
		TestFalse(TEXT("not failed"), Rule->HasFailed());
		TestTrue(TEXT("arming again"), Rule->IsArming());
		TestEqual(TEXT("the full limit is left"), Rule->GetTimeLeftS(), 30.f, 1e-4f);
		TestFalse(TEXT("a full run is needed again"), Fly(32.75f));
	});

	It("never reports less than zero time left", [this]()
	{
		Fly(50.f);
		TestEqual(TEXT("zero"), Rule->GetTimeLeftS(), 0.f, 1e-6f);
		TestFalse(TEXT("not arming once failed"), Rule->IsArming());
	});

	It("counts from the pickup with a zero arm delay", [this]()
	{
		Rule->ArmDelaySeconds = 0.f;
		Rule->Begin();
		Fly(10.f);
		TestEqual(TEXT("counting down at once"), Rule->GetTimeLeftS(), 20.f, 1e-4f);
		TestFalse(TEXT("not failed before the limit"), Fly(19.75f));
		TestTrue(TEXT("fails at the limit"), Fly(0.25f));
	});

	It("shows whole seconds, rounded up, at or over the decimal threshold", [this]()
	{
		TestEqual(TEXT("12.4"), TimeLimitRule::CountdownNumber(12.4f, 10.f, 1), FString(TEXT("13")));
		TestEqual(TEXT("exactly the threshold"), TimeLimitRule::CountdownNumber(10.f, 10.f, 1), FString(TEXT("10")));
		TestEqual(TEXT("a zero threshold never shows decimals"), TimeLimitRule::CountdownNumber(9.4f, 0.f, 1), FString(TEXT("10")));
		TestEqual(TEXT("zero places never shows decimals"), TimeLimitRule::CountdownNumber(9.4f, 10.f, 0), FString(TEXT("10")));
	});

	It("shows decimals, rounded up to the last place, under the threshold", [this]()
	{
		TestEqual(TEXT("9.94"), TimeLimitRule::CountdownNumber(9.94f, 10.f, 1), FString(TEXT("10.0")));
		TestEqual(TEXT("9.90 is already on the grid"), TimeLimitRule::CountdownNumber(9.9f, 10.f, 1), FString(TEXT("9.9")));
		TestEqual(TEXT("9.84"), TimeLimitRule::CountdownNumber(9.84f, 10.f, 1), FString(TEXT("9.9")));
		TestEqual(TEXT("two places"), TimeLimitRule::CountdownNumber(4.561f, 10.f, 2), FString(TEXT("4.57")));
		TestEqual(TEXT("three places"), TimeLimitRule::CountdownNumber(9.8761f, 10.f, 3), FString(TEXT("9.877")));
		TestEqual(TEXT("three places, a grid value"), TimeLimitRule::CountdownNumber(9.876f, 10.f, 3), FString(TEXT("9.876")));
		TestEqual(TEXT("three places, the top grid value"), TimeLimitRule::CountdownNumber(9.999f, 10.f, 3),
			FString(TEXT("9.999")));
		TestEqual(TEXT("zero"), TimeLimitRule::CountdownNumber(0.f, 10.f, 1), FString(TEXT("0.0")));
		TestEqual(TEXT("under zero is zero"), TimeLimitRule::CountdownNumber(-2.f, 10.f, 1), FString(TEXT("0.0")));
	});

	It("describes its HUD bar: the countdown, with the words from its own formats", [this]()
	{
		Rule->Hud.IntroFormat = FText::FromString(TEXT("Limit {0}"));
		Rule->Hud.TitleFormat = FText::FromString(TEXT("Left {0}"));
		Rule->Hud.FailedText = FText::FromString(TEXT("Late"));

		FHudSpeedRequirement Requirement = Rule->HudRequirement();
		TestTrue(TEXT("active and arming after the pickup"), Requirement.bActive && Requirement.bArming && !Requirement.bFailed);
		TestEqual(TEXT("limit"), Requirement.TimeLimitS, 30.f);
		TestEqual(TEXT("time left while arming"), Requirement.TimeLeftS.Get(-1.f), 30.f);
		TestEqual(TEXT("intro names the limit"), Requirement.IntroText.ToString(), FString(TEXT("Limit 30")));
		TestEqual(TEXT("failure text"), Requirement.FailedText.ToString(), FString(TEXT("Late")));
		TestTrue(TEXT("no countdown line under the bar"), Requirement.AlertFormat.IsEmpty() && !Requirement.GraceLeftS.IsSet());

		Fly(3.f + 17.5f);
		Requirement = Rule->HudRequirement();
		TestFalse(TEXT("judging"), Requirement.bArming);
		TestEqual(TEXT("whole seconds at 12.5 left"), Requirement.TitleText.ToString(), FString(TEXT("Left 13")));

		Fly(3.25f);
		TestEqual(TEXT("one decimal at 9.25 left"), Rule->HudRequirement().TitleText.ToString(), FString(TEXT("Left 9.3")));

		Rule->DecimalBelowS = 0.f;
		TestEqual(TEXT("whole seconds with no decimal threshold"), Rule->HudRequirement().TitleText.ToString(), FString(TEXT("Left 10")));

		Fly(20.f);
		TestTrue(TEXT("failed"), Rule->HudRequirement().bFailed);
	});

	It("asks for the time limit pickup banner", [this]()
	{
		TestTrue(TEXT("kind"), Rule->PickupBannerKind() == EHudBannerKind::TimeLimitPickup);
	});

	It("keeps the express words and decimals as its defaults", [this]()
	{
		const UTimeLimitRule* Defaults = GetDefault<UTimeLimitRule>();
		const auto Source = [](const FText& Text) { return FTextInspector::GetSourceString(Text) ? *FTextInspector::GetSourceString(Text) : FString(); };
		TestEqual(TEXT("pickup banner"), Source(Defaults->Hud.PickupBannerText), FString(TEXT("特急便 配達開始")));
		TestEqual(TEXT("failed delivery banner"), Source(Defaults->Hud.FailedDeliveryBannerText), FString(TEXT("特急便：時間切れ！")));
		TestEqual(TEXT("intro"), Source(Defaults->Hud.IntroFormat), FString(TEXT("制限時間：{0}秒")));
		TestEqual(TEXT("title"), Source(Defaults->Hud.TitleFormat), FString(TEXT("特急便：残り{0}秒")));
		TestEqual(TEXT("failure"), Source(Defaults->Hud.FailedText), FString(TEXT("特急便：時間切れ！")));
		TestEqual(TEXT("decimals under"), Defaults->DecimalBelowS, 10.f);
		TestEqual(TEXT("decimal places"), Defaults->DecimalPlaces, 1);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
