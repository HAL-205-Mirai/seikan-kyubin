#include "Misc/AutomationTest.h"
#include "FlightContact.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightContactSpec, "FlightControl.Core.FlightContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;

END_DEFINE_SPEC(FFlightContactSpec)

void FFlightContactSpec::Define()
{
	BeforeEach([this]() { P = FFlightBodyParams(); });

	It("detects contact from a recent hit or low altitude", [this]()
	{
		TestTrue(TEXT("recent hit"), FlightContact::IsInContact(0.1, true, 5.f, P));
		TestTrue(TEXT("low"), FlightContact::IsInContact(1.0, true, 0.2f, P));
		TestFalse(TEXT("high"), FlightContact::IsInContact(1.0, true, 0.3f, P));
		TestFalse(TEXT("no ground"), FlightContact::IsInContact(1.0, false, 0.f, P));
	});

	It("debounces LANDED and resets on any violation", [this]()
	{
		FFlightLandingDetector Detector;
		for (int32 Step = 0; Step < 3; ++Step)
		{
			Detector.Update(true, 0.1f, 1.f, 0.125f, P);
		}
		TestFalse(TEXT("0.375 s"), Detector.bLanded);
		TestTrue(TEXT("0.5 s"), Detector.Update(true, 0.1f, 1.f, 0.125f, P));
		TestFalse(TEXT("moving"), Detector.Update(true, 1.0f, 1.f, 0.125f, P));
		TestEqual(TEXT("timer reset"), Detector.HeldTime, 0.f);
		TestFalse(TEXT("spinning"), Detector.Update(true, 0.1f, 10.f, 0.125f, P));
		TestFalse(TEXT("no contact"), Detector.Update(false, 0.1f, 1.f, 0.125f, P));
	});

	It("measures impact speed independent of the normal's sign", [this]()
	{
		const FVector Down(0.0, 0.0, -500.0);
		const FVector Center(0.0, 0.0, 300.0);
		TestEqual(TEXT("normal up"), FlightContact::ImpactSpeedMs(Down, FVector::UpVector, Center, FVector::ZeroVector), 5.f, 1e-4f);
		TestEqual(TEXT("normal down"), FlightContact::ImpactSpeedMs(Down, -FVector::UpVector, Center, FVector::ZeroVector), 5.f, 1e-4f);
		TestEqual(TEXT("separating"), FlightContact::ImpactSpeedMs(-Down, FVector::UpVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
		TestEqual(TEXT("sliding"), FlightContact::ImpactSpeedMs(FVector(500.0, 0.0, 0.0), FVector::UpVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
		TestEqual(TEXT("no normal"), FlightContact::ImpactSpeedMs(Down, FVector::ZeroVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
	});

	It("filters and classifies impacts", [this]()
	{
		TestFalse(TEXT("resting"), FlightContact::IsRecordableImpact(0.29f, P));
		TestTrue(TEXT("recorded"), FlightContact::IsRecordableImpact(0.3f, P));
		TestTrue(TEXT("normal"), FlightContact::ClassifyImpact(2.9f, P) == EFlightImpactSeverity::Normal);
		TestTrue(TEXT("warn"), FlightContact::ClassifyImpact(3.f, P) == EFlightImpactSeverity::Warn);
		TestTrue(TEXT("still warn"), FlightContact::ClassifyImpact(7.99f, P) == EFlightImpactSeverity::Warn);
		TestTrue(TEXT("danger"), FlightContact::ClassifyImpact(8.f, P) == EFlightImpactSeverity::Danger);
	});
}

#endif
