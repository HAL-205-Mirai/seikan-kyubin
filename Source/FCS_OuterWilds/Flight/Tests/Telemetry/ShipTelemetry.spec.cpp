#include "Misc/AutomationTest.h"
#include "Flight/Telemetry/ShipTelemetry.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShipTelemetrySpec, "FCS.Flight.Telemetry.ShipTelemetry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipFlightParams P;

END_DEFINE_SPEC(FShipTelemetrySpec)

void FShipTelemetrySpec::Define()
{
	BeforeEach([this]() { P = FShipFlightParams(); });

	It("splits velocity into total, horizontal and signed vertical m/s", [this]()
	{
		float Speed = 0.f, HSpeed = 0.f, VSpeed = 0.f;
		ShipTelemetry::SplitVelocity(FVector(300.0, 400.0, -120.0), Speed, HSpeed, VSpeed);
		TestEqual(TEXT("speed"), Speed, 5.14198f, 1e-4f);
		TestEqual(TEXT("horizontal"), HSpeed, 5.f, 1e-4f);
		TestEqual(TEXT("vertical"), VSpeed, -1.2f, 1e-4f);
	});

	It("measures altitude from the hull bottom, never negative", [this]()
	{
		TestEqual(TEXT("above"), ShipTelemetry::AltitudeFromTrace(500.f, P), 2.015f, 1e-4f);
		TestEqual(TEXT("resting"), ShipTelemetry::AltitudeFromTrace(200.f, P), 0.f, 1e-6f);
	});
}

#endif
