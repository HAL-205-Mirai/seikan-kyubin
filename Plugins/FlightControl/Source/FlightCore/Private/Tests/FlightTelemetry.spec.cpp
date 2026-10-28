#include "Misc/AutomationTest.h"
#include "FlightTelemetry.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightTelemetrySpec, "FlightControl.Core.FlightTelemetry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;

END_DEFINE_SPEC(FFlightTelemetrySpec)

void FFlightTelemetrySpec::Define()
{
	BeforeEach([this]() { P = FFlightBodyParams(); });

	It("splits velocity into total, horizontal and signed vertical m/s", [this]()
	{
		float Speed = 0.f, HSpeed = 0.f, VSpeed = 0.f;
		FlightTelemetry::SplitVelocity(FVector(300.0, 400.0, -120.0), Speed, HSpeed, VSpeed);
		TestEqual(TEXT("speed"), Speed, 5.14198f, 1e-4f);
		TestEqual(TEXT("horizontal"), HSpeed, 5.f, 1e-4f);
		TestEqual(TEXT("vertical"), VSpeed, -1.2f, 1e-4f);
	});

	It("measures altitude from the hull bottom, never negative", [this]()
	{
		P.GroundClearance = 2.985f;
		TestEqual(TEXT("above"), FlightTelemetry::AltitudeFromTrace(500.f, P), 2.015f, 1e-4f);
		TestEqual(TEXT("resting"), FlightTelemetry::AltitudeFromTrace(200.f, P), 0.f, 1e-6f);
	});
}

#endif
