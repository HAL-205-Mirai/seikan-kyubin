#include "Misc/AutomationTest.h"
#include "FlightCameraRoll.h"
#include "FlightControlParams.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightCameraRollSpec, "FlightControl.Core.FlightCameraRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;

	/** The roll after updating at the yaw rate for Seconds (in fixed 1/120 s steps), reset first. */
	float RollAfter(float YawRateDeg, float Seconds, float Dt = 1.f / 120.f)
	{
		FFlightCameraRoll Roll;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Roll.Update(YawRateDeg, Dt, C);
		}
		return Roll.RollDeg;
	}

END_DEFINE_SPEC(FFlightCameraRollSpec)

void FFlightCameraRollSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
	});

	It("eases to CameraRollMax at the full turn rate, right down for a right yaw", [this]()
	{
		TestEqual(TEXT("90 deg/s for 3 s"), RollAfter(90.f, 3.f), 15.f, 0.2f);
		TestEqual(TEXT("-90 deg/s for 3 s"), RollAfter(-90.f, 3.f), -15.f, 0.2f);
	});

	It("does not roll inside CameraRollDeadzone", [this]()
	{
		// 4 / 60 = 0.067, under the 0.1 deadzone, for as long as it updates.
		TestEqual(TEXT("4 deg/s stays level"), RollAfter(4.f, 2.f), 0.f, 1e-6f);
	});

	It("eases by 1 - exp(-CameraRollInterpSpeed x Dt)", [this]()
	{
		// 30 / 60 = 0.5 of the turn rate: the target is 7.5, and a 1 s step at 3/s eases most of the way there.
		TestEqual(TEXT("30 deg/s for 1 s"), RollAfter(30.f, 1.f), 7.5f * (1.f - FMath::Exp(-3.f)), 0.01f);
	});

	It("resets to level", [this]()
	{
		FFlightCameraRoll Roll;
		Roll.RollDeg = 12.f;
		Roll.Reset();
		TestEqual(TEXT("reset"), Roll.RollDeg, 0.f);
	});

	It("does not move without a step", [this]()
	{
		FFlightCameraRoll Roll;
		Roll.RollDeg = 6.f;
		Roll.Update(60.f, 0.f, C);
		TestEqual(TEXT("Dt 0"), Roll.RollDeg, 6.f);
		Roll.Update(60.f, -0.01f, C);
		TestEqual(TEXT("Dt below 0"), Roll.RollDeg, 6.f);
	});

	It("clamps CameraRollMax, rolls none at a zero TurnRate, and lands on the target at a zero speed", [this]()
	{
		C.CameraRollMax = 90.f;
		C.CameraRollInterpSpeed = 0.f; // 0: at once, so only the target matters
		TestEqual(TEXT("clamped at FlightCoreLimits::MaxCameraRoll"), RollAfter(90.f, 0.01f), 45.f, 1e-6f);
		C.CameraRollMax = 15.f;
		C.TurnRate = 0.f;
		TestEqual(TEXT("no TurnRate: no roll"), RollAfter(90.f, 0.01f), 0.f, 1e-6f);
		C.TurnRate = 60.f;
		TestEqual(TEXT("InterpSpeed 0: the target at once"), RollAfter(30.f, 0.01f), 7.5f, 1e-6f);
	});
}

#endif
