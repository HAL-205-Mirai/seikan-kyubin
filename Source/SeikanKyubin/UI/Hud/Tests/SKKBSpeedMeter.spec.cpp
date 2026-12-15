#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBSpeedMeterViewModel.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSpeedMeterSpec, "SKKB.Hud.SpeedMeter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TStrongObjectPtr<USKKBSpeedMeterViewModel> ViewModel;
	int32 SpeedTextBroadcasts = 0;
	int32 DriftBroadcasts = 0;
	int32 BurningBroadcasts = 0;
	int32 SpeedMsBroadcasts = 0;

END_DEFINE_SPEC(FSKKBSpeedMeterSpec)

void FSKKBSpeedMeterSpec::Define()
{
	BeforeEach([this]()
	{
		SpeedTextBroadcasts = 0;
		DriftBroadcasts = 0;
		BurningBroadcasts = 0;
		SpeedMsBroadcasts = 0;
		ViewModel.Reset(NewObject<USKKBSpeedMeterViewModel>(GetTransientPackage()));
		ViewModel->AddFieldValueChangedDelegate(
			USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::SpeedText,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[this](UObject*, UE::FieldNotification::FFieldId) { ++SpeedTextBroadcasts; }));
		ViewModel->AddFieldValueChangedDelegate(
			USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::Drift01,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[this](UObject*, UE::FieldNotification::FFieldId) { ++DriftBroadcasts; }));
		ViewModel->AddFieldValueChangedDelegate(
			USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::bBurning,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[this](UObject*, UE::FieldNotification::FFieldId) { ++BurningBroadcasts; }));
		ViewModel->AddFieldValueChangedDelegate(
			USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::SpeedMs,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[this](UObject*, UE::FieldNotification::FFieldId) { ++SpeedMsBroadcasts; }));
	});

	AfterEach([this]()
	{
		ViewModel.Reset();
	});

	It("shows the speed in whole m/s", [this]()
	{
		ViewModel->SetSpeedMs(59.6f);
		TestEqual(TEXT("60"), ViewModel->GetSpeedText().ToString(), FString(TEXT("60")));
		TestEqual(TEXT("one broadcast"), SpeedTextBroadcasts, 1);
	});

	It("does not broadcast while the integer is unchanged", [this]()
	{
		ViewModel->SetSpeedMs(99.8f);
		ViewModel->SetSpeedMs(100.2f);
		TestEqual(TEXT("still one broadcast"), SpeedTextBroadcasts, 1);
		TestEqual(TEXT("still 100"), ViewModel->GetSpeedText().ToString(), FString(TEXT("100")));
	});

	It("broadcasts again when the integer changes", [this]()
	{
		ViewModel->SetSpeedMs(100.f);
		ViewModel->SetSpeedMs(120.f);
		TestEqual(TEXT("two broadcasts"), SpeedTextBroadcasts, 2);
		TestEqual(TEXT("120"), ViewModel->GetSpeedText().ToString(), FString(TEXT("120")));
	});

	It("shows at most 999 and at least 0", [this]()
	{
		ViewModel->SetSpeedMs(5000.f);
		TestEqual(TEXT("upper bound"), ViewModel->GetSpeedText().ToString(), FString(TEXT("999")));
		ViewModel->SetSpeedMs(-3.f);
		TestEqual(TEXT("lower bound"), ViewModel->GetSpeedText().ToString(), FString(TEXT("0")));
	});

	It("stores the speed in m/s and broadcasts it", [this]()
	{
		ViewModel->SetSpeedMs(27.78f);
		TestEqual(TEXT("speed"), ViewModel->GetSpeedMs(), 27.78f);
		TestEqual(TEXT("one broadcast"), SpeedMsBroadcasts, 1);
		ViewModel->SetSpeedMs(27.80f);
		TestEqual(TEXT("speed follows within the same km/h"), ViewModel->GetSpeedMs(), 27.80f);
		TestEqual(TEXT("second broadcast"), SpeedMsBroadcasts, 2);
	});

	It("clamps the boost energy to 0..1", [this]()
	{
		ViewModel->SetBoostEnergy01(1.4f);
		TestEqual(TEXT("above 1"), ViewModel->GetBoostEnergy01(), 1.f);
		ViewModel->SetBoostEnergy01(-0.2f);
		TestEqual(TEXT("below 0"), ViewModel->GetBoostEnergy01(), 0.f);
	});

	It("broadcasts a drift change", [this]()
	{
		ViewModel->SetDrift01(0.5f);
		TestEqual(TEXT("drift value"), ViewModel->GetDrift01(), 0.5f);
		TestEqual(TEXT("one broadcast"), DriftBroadcasts, 1);
	});

	It("broadcasts a burning change once", [this]()
	{
		ViewModel->SetBurning(true);
		TestTrue(TEXT("burning"), ViewModel->IsBurning());
		TestEqual(TEXT("one broadcast"), BurningBroadcasts, 1);
		ViewModel->SetBurning(true);
		TestEqual(TEXT("same value, still one"), BurningBroadcasts, 1);
	});

	It("broadcasts the speed caps only when they change", [this]()
	{
		int32 CapBroadcasts = 0;
		for (const UE::FieldNotification::FFieldId Field : { USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::CruiseCapMs,
			USKKBSpeedMeterViewModel::FFieldNotificationClassDescriptor::BoostCapMs })
		{
			ViewModel->AddFieldValueChangedDelegate(Field, INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[&CapBroadcasts](UObject*, UE::FieldNotification::FFieldId) { ++CapBroadcasts; }));
		}
		ViewModel->SetSpeedCaps(69.f, 127.f);
		TestEqual(TEXT("cruise"), ViewModel->GetCruiseCapMs(), 69.f);
		TestEqual(TEXT("boost"), ViewModel->GetBoostCapMs(), 127.f);
		TestEqual(TEXT("both broadcast"), CapBroadcasts, 2);
		ViewModel->SetSpeedCaps(69.f, 127.f);
		TestEqual(TEXT("same caps, no broadcast"), CapBroadcasts, 2);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
