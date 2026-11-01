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

	Describe("HeadingDeg", [this]()
	{
		It("reads the flat forward direction as a yaw in degrees", [this]()
		{
			TestEqual(TEXT("+X"), FlightTelemetry::HeadingDeg(FVector(1.0, 0.0, 0.0), 0.f), 0.f, 1e-3f);
			TestEqual(TEXT("+Y"), FlightTelemetry::HeadingDeg(FVector(0.0, 1.0, 0.0), 0.f), 90.f, 1e-3f);
			TestEqual(TEXT("-X"), FlightTelemetry::HeadingDeg(FVector(-1.0, 0.0, 0.0), 0.f), 180.f, 1e-3f);
			TestEqual(TEXT("-Y"), FlightTelemetry::HeadingDeg(FVector(0.0, -1.0, 0.0), 0.f), 270.f, 1e-3f);
		});

		It("wraps a negative yaw and a full turn into [0, 360)", [this]()
		{
			TestEqual(TEXT("-1 deg"), FlightTelemetry::HeadingDeg(FRotator(0.0, -1.0, 0.0).Vector(), 0.f), 359.f, 1e-3f);
			TestEqual(TEXT("360 deg"), FlightTelemetry::HeadingDeg(FRotator(0.0, 360.0, 0.0).Vector(), 0.f), 0.f, 1e-3f);
			// A hair south of +X: as a float the wrapped angle rounds up to exactly 360, outside the range.
			const float SubMicro = FlightTelemetry::HeadingDeg(FVector(1.0, -1e-8, 0.0), 0.f);
			TestTrue(TEXT("not 360"), SubMicro < 360.f);
			TestTrue(TEXT("not negative"), SubMicro >= 0.f);
		});

		It("ignores the pitch and keeps the last heading when the nose is nearly vertical", [this]()
		{
			TestEqual(TEXT("pitched nose"), FlightTelemetry::HeadingDeg(FRotator(60.0, 30.0, 0.0).Vector(), 0.f), 30.f, 1e-3f);
			TestEqual(TEXT("nearly vertical"), FlightTelemetry::HeadingDeg(FVector(1e-3, 0.0, 1.0), 123.f), 123.f, 1e-3f);
		});
	});
}

#endif
