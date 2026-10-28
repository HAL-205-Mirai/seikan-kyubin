#include "Misc/AutomationTest.h"
#include "Flight/Telemetry/ShipContact.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShipContactSpec, "FCS.Flight.Telemetry.ShipContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipFlightParams P;

END_DEFINE_SPEC(FShipContactSpec)

void FShipContactSpec::Define()
{
	BeforeEach([this]() { P = FShipFlightParams(); });

	It("detects contact from a recent hit or low altitude", [this]()
	{
		TestTrue(TEXT("recent hit"), ShipContact::IsInContact(0.1, true, 5.f, P));
		TestTrue(TEXT("low"), ShipContact::IsInContact(1.0, true, 0.2f, P));
		TestFalse(TEXT("high"), ShipContact::IsInContact(1.0, true, 0.3f, P));
		TestFalse(TEXT("no ground"), ShipContact::IsInContact(1.0, false, 0.f, P));
	});

	It("debounces LANDED and resets on any violation", [this]()
	{
		FLandingDetector Detector;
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
		TestEqual(TEXT("normal up"), ShipContact::ImpactSpeedMs(Down, FVector::UpVector, Center, FVector::ZeroVector), 5.f, 1e-4f);
		TestEqual(TEXT("normal down"), ShipContact::ImpactSpeedMs(Down, -FVector::UpVector, Center, FVector::ZeroVector), 5.f, 1e-4f);
		TestEqual(TEXT("separating"), ShipContact::ImpactSpeedMs(-Down, FVector::UpVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
		TestEqual(TEXT("sliding"), ShipContact::ImpactSpeedMs(FVector(500.0, 0.0, 0.0), FVector::UpVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
		TestEqual(TEXT("no normal"), ShipContact::ImpactSpeedMs(Down, FVector::ZeroVector, Center, FVector::ZeroVector), 0.f, 1e-6f);
	});

	It("filters and classifies impacts", [this]()
	{
		TestFalse(TEXT("resting"), ShipContact::IsRecordableImpact(0.29f, P));
		TestTrue(TEXT("recorded"), ShipContact::IsRecordableImpact(0.3f, P));
		TestTrue(TEXT("normal"), ShipContact::ClassifyImpact(2.9f, P) == EImpactSeverity::Normal);
		TestTrue(TEXT("warn"), ShipContact::ClassifyImpact(3.f, P) == EImpactSeverity::Warn);
		TestTrue(TEXT("still warn"), ShipContact::ClassifyImpact(7.99f, P) == EImpactSeverity::Warn);
		TestTrue(TEXT("danger"), ShipContact::ClassifyImpact(8.f, P) == EImpactSeverity::Danger);
	});
}

#endif
