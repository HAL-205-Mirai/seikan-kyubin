#include "Misc/AutomationTest.h"
#include "FlightTelemetry.h"

#include <cmath>
#include <limits>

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

		It("never reports negative zero, so the HUD does not print -0", [this]()
		{
			const float Zero = FlightTelemetry::HeadingDeg(FVector(1.0, -0.0, 0.0), 5.f);
			TestEqual(TEXT("due +X"), Zero, 0.f, 1e-6f);
			TestFalse(TEXT("not negative zero"), std::signbit(Zero));
		});

		It("returns 0 for a forward that is not a number, never NaN", [this]()
		{
			const double NotANumber = std::numeric_limits<double>::quiet_NaN();
			const float Heading = FlightTelemetry::HeadingDeg(FVector(NotANumber, NotANumber, 0.0), 5.f);
			TestFalse(TEXT("not NaN"), FMath::IsNaN(Heading));
			TestEqual(TEXT("zero"), Heading, 0.f, 1e-6f);
		});

		It("ignores the pitch and keeps the last heading when the nose is nearly vertical", [this]()
		{
			TestEqual(TEXT("pitched nose"), FlightTelemetry::HeadingDeg(FRotator(60.0, 30.0, 0.0).Vector(), 0.f), 30.f, 1e-3f);
			// The threshold is a flat length of 0.01 (1e-4 squared) on a unit Forward: 1e-3 is under it, 0.0122 over.
			TestEqual(TEXT("nearly vertical"), FlightTelemetry::HeadingDeg(FVector(1e-3, 0.0, 1.0).GetSafeNormal(), 123.f), 123.f, 1e-3f);
			TestEqual(TEXT("just above the threshold"), FlightTelemetry::HeadingDeg(FVector(0.0122, 0.0, 1.0).GetSafeNormal(), 123.f), 0.f, 1e-3f);
		});
	});
}

#endif
