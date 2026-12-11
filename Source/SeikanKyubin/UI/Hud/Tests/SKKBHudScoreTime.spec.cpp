#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudScoreCounter.h"
#include "UI/Hud/SKKBHudTimeViewModel.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudTimeSpec, "SKKB.Hud.Time",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TStrongObjectPtr<USKKBHudTimeViewModel> ViewModel;
	int32 TimeTextBroadcasts = 0;

END_DEFINE_SPEC(FSKKBHudTimeSpec)

void FSKKBHudTimeSpec::Define()
{
	BeforeEach([this]()
	{
		TimeTextBroadcasts = 0;
		ViewModel.Reset(NewObject<USKKBHudTimeViewModel>(GetTransientPackage()));
		ViewModel->AddFieldValueChangedDelegate(
			USKKBHudTimeViewModel::FFieldNotificationClassDescriptor::TimeText,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[this](UObject*, UE::FieldNotification::FFieldId) { ++TimeTextBroadcasts; }));
	});

	AfterEach([this]()
	{
		ViewModel.Reset();
	});

	It("rounds the seconds up as mm:ss", [this]()
	{
		ViewModel->SetTimeLeftS(172.2f);
		TestEqual(TEXT("02:53"), ViewModel->GetTimeText().ToString(), FString(TEXT("02:53")));
	});

	It("shows 00:00 at zero and below", [this]()
	{
		ViewModel->SetTimeLeftS(0.f);
		TestEqual(TEXT("zero"), ViewModel->GetTimeText().ToString(), FString(TEXT("00:00")));
		ViewModel->SetTimeLeftS(-3.f);
		TestEqual(TEXT("negative"), ViewModel->GetTimeText().ToString(), FString(TEXT("00:00")));
	});

	It("broadcasts only when the whole second changes", [this]()
	{
		ViewModel->SetTimeLeftS(10.9f);
		ViewModel->SetTimeLeftS(10.2f);
		TestEqual(TEXT("same second"), TimeTextBroadcasts, 1);
		ViewModel->SetTimeLeftS(9.9f);
		TestEqual(TEXT("next second"), TimeTextBroadcasts, 2);
	});
}

BEGIN_DEFINE_SPEC(FSKKBHudScoreCounterSpec, "SKKB.Hud.ScoreCounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBHudScoreCounter Counter;
	FSKKBHudScoreCounterParams Params;

END_DEFINE_SPEC(FSKKBHudScoreCounterSpec)

void FSKKBHudScoreCounterSpec::Define()
{
	BeforeEach([this]()
	{
		Counter = FSKKBHudScoreCounter();
		Params = FSKKBHudScoreCounterParams();
		Counter.Advance(1000.0, 0.f, Params);
	});

	It("snaps to the first target", [this]()
	{
		TestEqual(TEXT("displayed"), Counter.GetDisplayed(), 1000.0);
		TestFalse(TEXT("not counting"), Counter.IsCounting());
	});

	It("counts up to a higher target within the duration", [this]()
	{
		Counter.Advance(3000.0, 0.f, Params);
		Counter.Advance(3000.0, Params.DurationS * 0.5f, Params);
		TestTrue(TEXT("between"), Counter.GetDisplayed() > 1000.0 && Counter.GetDisplayed() < 3000.0);
		TestTrue(TEXT("pulse above 1"), Counter.GetPulseScale(Params) > 1.f);
		Counter.Advance(3000.0, Params.DurationS, Params);
		TestEqual(TEXT("reached"), Counter.GetDisplayed(), 3000.0);
		TestFalse(TEXT("stopped"), Counter.IsCounting());
		TestEqual(TEXT("pulse at rest"), Counter.GetPulseScale(Params), 1.f);
	});

	It("eases out: more than half of the way at half the time", [this]()
	{
		Counter.Advance(3000.0, 0.f, Params);
		Counter.Advance(3000.0, Params.DurationS * 0.5f, Params);
		TestEqual(TEXT("1 - 0.5^3 of 2000"), Counter.GetDisplayed(), 1000.0 + 2000.0 * 0.875, 0.01);
	});

	It("snaps without a count-up when the target drops", [this]()
	{
		Counter.Advance(0.0, 0.016f, Params);
		TestEqual(TEXT("displayed"), Counter.GetDisplayed(), 0.0);
		TestFalse(TEXT("not counting"), Counter.IsCounting());
		TestEqual(TEXT("no pulse"), Counter.GetPulseScale(Params), 1.f);
	});

	It("formats a whole number zero-filled to six digits", [this]()
	{
		TestEqual(TEXT("zero"), SKKBHudScore::FormatScore(0.0).ToString(), FString(TEXT("000000")));
		TestEqual(TEXT("2400"), SKKBHudScore::FormatScore(2400.0).ToString(), FString(TEXT("002400")));
		TestEqual(TEXT("rounded"), SKKBHudScore::FormatScore(1234.6).ToString(), FString(TEXT("001235")));
		TestEqual(TEXT("six digits"), SKKBHudScore::FormatScore(999999.0).ToString(), FString(TEXT("999999")));
		TestEqual(TEXT("more than six digits in full"), SKKBHudScore::FormatScore(1234567.0).ToString(), FString(TEXT("1234567")));
	});

	It("holds a higher total while the ghost flies", [this]()
	{
		TestEqual(TEXT("held"), SKKBHudScore::ShownTarget(3000.0, 1000.0, true), 1000.0);
		TestEqual(TEXT("a lower total passes"), SKKBHudScore::ShownTarget(0.0, 1000.0, true), 0.0);
		TestEqual(TEXT("no ghost"), SKKBHudScore::ShownTarget(3000.0, 1000.0, false), 3000.0);
	});
}

#endif
