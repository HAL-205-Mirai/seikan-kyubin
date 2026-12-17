#include "Misc/AutomationTest.h"

#include "Delivery/Orders/SeedRule.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeedRuleSpec, "SKKB.Delivery.SeedRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USeedRule* Rule = nullptr;

	void Receive(int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Rule->NotifyCargoReceived();
		}
	}

END_DEFINE_SPEC(FSeedRuleSpec)

void FSeedRuleSpec::Define()
{
	BeforeEach([this]()
	{
		Rule = NewObject<USeedRule>(GetTransientPackage());
		Rule->RequiredCargoCount = 10;
		Rule->Begin();
	});

	AfterEach([this]()
	{
		Rule = nullptr;
	});

	It("cannot deliver until the required count of cargo was received", [this]()
	{
		TestFalse(TEXT("none received"), Rule->CanDeliver());
		Receive(9);
		TestFalse(TEXT("one short"), Rule->CanDeliver());
		Receive(1);
		TestTrue(TEXT("met"), Rule->CanDeliver());
	});

	It("caps the count at the required count", [this]()
	{
		Receive(15);
		TestEqual(TEXT("count"), Rule->GetDeliveredCount(), 10);
		TestEqual(TEXT("progress"), Rule->Progress01(), 1.f, 1e-4f);
	});

	It("starts over on Begin", [this]()
	{
		Receive(10);
		Rule->Begin();
		TestEqual(TEXT("count"), Rule->GetDeliveredCount(), 0);
		TestFalse(TEXT("cannot deliver"), Rule->CanDeliver());
	});

	It("never fails and ignores speed", [this]()
	{
		TestFalse(TEXT("sample"), Rule->Sample(0.f, 100.f));
		TestFalse(TEXT("failed"), Rule->HasFailed());
		Receive(10);
		TestFalse(TEXT("sample after met"), Rule->Sample(500.f, 1.f));
		TestFalse(TEXT("failed after met"), Rule->HasFailed());
	});

	It("reports progress from zero to one", [this]()
	{
		TestEqual(TEXT("0"), Rule->Progress01(), 0.f, 1e-4f);
		Receive(3);
		TestEqual(TEXT("0.3"), Rule->Progress01(), 0.3f, 1e-4f);
		Receive(7);
		TestEqual(TEXT("1"), Rule->Progress01(), 1.f, 1e-4f);
	});

	It("changes the HUD title from progress to the ready text", [this]()
	{
		Rule->Hud.TitleFormat = FText::FromString(TEXT("Growing {0}/{1}"));
		Rule->ReadyText = FText::FromString(TEXT("Ready"));
		Receive(3);

		FHudSpeedRequirement Requirement = Rule->HudRequirement();
		TestTrue(TEXT("not failed"), !Requirement.bFailed);
		TestEqual(TEXT("title"), Requirement.TitleText.ToString(), FString(TEXT("Growing 3/10")));

		Receive(7);
		TestEqual(TEXT("ready title"), Rule->HudRequirement().TitleText.ToString(), FString(TEXT("Ready")));
	});

	It("keeps the seed words as its defaults", [this]()
	{
		const USeedRule* Defaults = GetDefault<USeedRule>();
		const auto Source = [](const FText& Text) { return FTextInspector::GetSourceString(Text) ? *FTextInspector::GetSourceString(Text) : FString(); };
		TestEqual(TEXT("hint repeat"), Defaults->Hud.HintRepeatSeconds, 15.f);
		TestEqual(TEXT("required"), Defaults->RequiredCargoCount, 10);
		TestEqual(TEXT("title"), Source(Defaults->Hud.TitleFormat), FString(TEXT("種子便：育成中{0}/{1}")));
		TestEqual(TEXT("start toast"), Source(Defaults->Hud.StartToastText), FString(TEXT("貨物を{0}個届けて、種を育てよう！")));
		TestEqual(TEXT("hint toast"), Source(Defaults->Hud.HintToastText), FString(TEXT("貨物を惑星に届けると、種が育つよ")));
		TestEqual(TEXT("ready toast"), Source(Defaults->Hud.ReadyToastText), FString(TEXT("種が育った！目的地へ届けよう！")));
		TestEqual(TEXT("ready title"), Source(Defaults->ReadyText), FString(TEXT("種子便：育った！届けよう")));
	});

	It("delivers after one cargo when one is required", [this]()
	{
		Rule->RequiredCargoCount = 1;
		TestFalse(TEXT("none received"), Rule->CanDeliver());
		Receive(1);
		TestTrue(TEXT("met"), Rule->CanDeliver());
		TestEqual(TEXT("progress"), Rule->Progress01(), 1.f, 1e-4f);
	});

	It("keeps the progress at one after more cargo than required", [this]()
	{
		Receive(10);
		Receive(5);
		TestEqual(TEXT("progress"), Rule->Progress01(), 1.f, 1e-4f);
		TestTrue(TEXT("still met"), Rule->CanDeliver());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
