#include "Misc/AutomationTest.h"
#include "FlightDebugText.h"
#include "FlightInputDevice.h"
#include "FlightTelemetry.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDebugTextSpec, "FlightControl.Core.FlightDebugText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FFlightDebugTextSpec)

void FFlightDebugTextSpec::Define()
{
	It("lays the telemetry out in ten fixed lines", [this]()
	{
		FFlightTelemetry T;
		T.SpeedMs = 12.34f;
		T.HSpeedMs = 12.0f;
		T.VSpeedMs = 2.0f;
		T.Throttle = 0.5f;
		T.bAfterburner = true;
		T.bAutoLevel = false;
		T.bHasGround = false;
		T.bHasImpact = false;
		const TArray<FString> Lines = FlightDebugText::Lines(
			T, FVector(100.0, -250.0, 3000.0), FRotator(10.0, 90.0, 0.0), FVector(1200.0, 0.0, 200.0));
		TestEqual(TEXT("line count"), Lines.Num(), 10);
		if (Lines.Num() != 10)
		{
			return;
		}
		TestEqual(TEXT("speed"), Lines[0], FString(TEXT("Speed 12.3 m/s (H 12.0, V 2.0)")));
		TestEqual(TEXT("position"), Lines[1], FString(TEXT("Position 1.0, -2.5, 30.0 m")));
		TestEqual(TEXT("rotation"), Lines[2], FString(TEXT("Rotation P 10.0  Y 90.0  R 0.0 deg")));
		TestEqual(TEXT("velocity"), Lines[3], FString(TEXT("Velocity 12.0, 0.0, 2.0 m/s")));
		TestEqual(TEXT("rates"), Lines[4], FString(TEXT("Rates R 0.0  P 0.0  Y 0.0 deg/s")));
		TestEqual(TEXT("throttle"), Lines[5], FString(TEXT("Throttle 0.50  Afterburner on  Auto-level off")));
		TestEqual(TEXT("model"), Lines[6], FString(TEXT("Model roll 0.0  pitch 0.0 deg")));
		TestEqual(TEXT("free look"), Lines[7], FString(TEXT("Free look off (0, 0 deg)")));
		TestEqual(TEXT("ground"), Lines[8], FString(TEXT("Altitude no ground  Landed no  Last impact none")));
		TestEqual(TEXT("device"), Lines[9], FString(TEXT("Device Keyboard/mouse")));
	});

	It("shows the measured values when there is ground, an impact and a gamepad", [this]()
	{
		FFlightTelemetry T;
		T.AltitudeM = 12.3f;
		T.bHasGround = true;
		T.bLanded = true;
		T.LastImpactMs = 7.5f;
		T.bHasImpact = true;
		T.bFreeLook = true;
		T.FreeLookOffset = FVector2D(30.0, -20.0);
		T.RatesDeg = FVector(4.0, -5.0, 6.0);
		T.VisualRollDeg = -12.0f;
		T.VisualPitchDeg = 8.0f;
		T.ActiveDevice = EFlightInputDevice::Gamepad;
		const TArray<FString> Lines = FlightDebugText::Lines(
			T, FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector);
		TestEqual(TEXT("line count"), Lines.Num(), 10);
		if (Lines.Num() != 10)
		{
			return;
		}
		TestEqual(TEXT("rates"), Lines[4], FString(TEXT("Rates R 4.0  P -5.0  Y 6.0 deg/s")));
		TestEqual(TEXT("model"), Lines[6], FString(TEXT("Model roll -12.0  pitch 8.0 deg")));
		TestEqual(TEXT("free look"), Lines[7], FString(TEXT("Free look on (30, -20 deg)")));
		TestEqual(TEXT("ground"), Lines[8], FString(TEXT("Altitude 12.3 m  Landed yes  Last impact 7.5 m/s")));
		TestEqual(TEXT("device"), Lines[9], FString(TEXT("Device Gamepad")));
	});
}

#endif
