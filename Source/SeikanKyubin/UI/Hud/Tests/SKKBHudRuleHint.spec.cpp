#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudRuleHint.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudRuleHintSpec, "SKKB.Hud.RuleHint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float RepeatS = 15.f;

	FSKKBHudRuleHintTimer Timer;

	ESKKBHudRuleHintAction Tick(float DeltaS, bool bArmed = true, float HintRepeatSeconds = RepeatS, bool bCanDeliver = false, int32 DeliveredCount = 0)
	{
		return Timer.Advance(DeltaS, bArmed, HintRepeatSeconds, bCanDeliver, DeliveredCount);
	}

END_DEFINE_SPEC(FSKKBHudRuleHintSpec)

void FSKKBHudRuleHintSpec::Define()
{
	BeforeEach([this]()
	{
		Timer = FSKKBHudRuleHintTimer();
	});

	It("flashes with the hint toast after 15 s idle, then flashes alone every 15 s", [this]()
	{
		TestTrue(TEXT("nothing before 15 s"), Tick(14.9f) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("first flash with the toast"), Tick(0.1f) == ESKKBHudRuleHintAction::FlashAndToast);
		TestTrue(TEXT("restarted"), Tick(14.9f) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("second flash alone"), Tick(0.1f) == ESKKBHudRuleHintAction::Flash);
		TestTrue(TEXT("third flash alone"), Tick(15.f) == ESKKBHudRuleHintAction::Flash);
	});

	It("restarts the wait when the delivered count changes", [this]()
	{
		Tick(10.f, true, RepeatS, false, 0);
		TestTrue(TEXT("count changed"), Tick(10.f, true, RepeatS, false, 1) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("10 s after the change"), Tick(4.9f, true, RepeatS, false, 1) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("15 s after the change"), Tick(10.1f, true, RepeatS, false, 1) == ESKKBHudRuleHintAction::FlashAndToast);
	});

	It("waits while not armed and counts from the arming", [this]()
	{
		TestTrue(TEXT("not armed"), Tick(100.f, false) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("armed, no time counted yet"), Tick(14.9f) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("15 s armed"), Tick(0.1f) == ESKKBHudRuleHintAction::FlashAndToast);
	});

	It("stops once the rule can deliver", [this]()
	{
		Tick(10.f);
		TestTrue(TEXT("can deliver"), Tick(10.f, true, RepeatS, true) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("still can deliver"), Tick(100.f, true, RepeatS, true) == ESKKBHudRuleHintAction::None);
	});

	It("does nothing without a repeat time", [this]()
	{
		TestTrue(TEXT("zero"), Tick(100.f, true, 0.f) == ESKKBHudRuleHintAction::None);
	});

	It("does nothing with a negative repeat time", [this]()
	{
		TestTrue(TEXT("negative"), Tick(100.f, true, -1.f) == ESKKBHudRuleHintAction::None);
	});

	It("asks for the hint toast again only after a reset", [this]()
	{
		TestTrue(TEXT("first"), Tick(15.f) == ESKKBHudRuleHintAction::FlashAndToast);
		Timer.Reset();
		TestTrue(TEXT("reset restarts the wait"), Tick(14.9f) == ESKKBHudRuleHintAction::None);
		TestTrue(TEXT("toast again for the next order"), Tick(0.1f) == ESKKBHudRuleHintAction::FlashAndToast);
	});
}

#endif
