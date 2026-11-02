#include "Misc/AutomationTest.h"
#include "FlightBodyParams.h"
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
		T.HeadingDeg = 123.4f; // apart from the rotation's yaw, so the line shows that the heading comes from the telemetry
		const FFlightBodyParams P;
		const TArray<FFlightDebugLine> Lines = FlightDebugText::Lines(
			T, P, FVector(100.0, -250.0, 3000.0), FRotator(10.0, 90.0, 0.0), FVector(1200.0, 0.0, 200.0));
		TestEqual(TEXT("line count"), Lines.Num(), 10);
		if (Lines.Num() != 10)
		{
			return;
		}
		TestEqualSensitive(TEXT("speed"), Lines[0].Text, FString(TEXT("Speed 44 km/h  12.3 m/s (H 12.0, V 2.0)")));
		TestEqualSensitive(TEXT("position"), Lines[1].Text, FString(TEXT("Position 1.0, -2.5, 30.0 m")));
		TestEqualSensitive(TEXT("rotation"), Lines[2].Text, FString(TEXT("Rotation P 10.0  Y 90.0  R 0.0 deg  heading 123.4")));
		TestEqualSensitive(TEXT("velocity"), Lines[3].Text, FString(TEXT("Velocity 12.0, 0.0, 2.0 m/s")));
		TestEqualSensitive(TEXT("rates"), Lines[4].Text, FString(TEXT("Rates R 0.0  P 0.0  Y 0.0 deg/s")));
		TestEqualSensitive(TEXT("throttle"), Lines[5].Text, FString(TEXT("Throttle [|||||.....]  50%  Afterburner on  Auto-level off")));
		TestEqualSensitive(TEXT("model"), Lines[6].Text, FString(TEXT("Model roll 0.0  pitch 0.0 deg")));
		TestEqualSensitive(TEXT("free look"), Lines[7].Text, FString(TEXT("Free look off (0, 0 deg)")));
		TestEqualSensitive(TEXT("ground"), Lines[8].Text, FString(TEXT("Altitude no ground  Landed no  Last impact none")));
		TestEqualSensitive(TEXT("device"), Lines[9].Text, FString(TEXT("Device Keyboard/mouse")));
		TestEqual(TEXT("speed colour"), Lines[0].Color, FColor::White);
		TestEqual(TEXT("position colour"), Lines[1].Color, FColor::White);
		TestEqual(TEXT("rotation colour"), Lines[2].Color, FColor::White);
		TestEqual(TEXT("velocity colour"), Lines[3].Color, FColor::White);
		TestEqual(TEXT("rates colour"), Lines[4].Color, FColor::White);
		TestEqual(TEXT("throttle colour while the afterburner is lit"), Lines[5].Color, FColor::Orange);
		TestEqual(TEXT("model colour"), Lines[6].Color, FColor::White);
		TestEqual(TEXT("free look colour"), Lines[7].Color, FColor::White);
		TestEqual(TEXT("impact colour with no impact"), Lines[8].Color, FColor::Silver);
		TestEqual(TEXT("device colour"), Lines[9].Color, FColor::White);
	});

	It("shows the measured values when there is ground, an impact and a gamepad", [this]()
	{
		FFlightTelemetry T;
		T.AltitudeM = 12.3f;
		T.bHasGround = true;
		T.bLanded = true;
		const FFlightBodyParams P;
		T.LastImpactMs = P.ImpactWarnSpeed;
		T.bHasImpact = true;
		T.bFreeLook = true;
		T.FreeLookOffset = FVector2D(30.0, -20.0);
		T.RatesDeg = FVector(4.0, -5.0, 6.0);
		T.VisualRollDeg = -12.0f;
		T.VisualPitchDeg = 8.0f;
		T.ActiveDevice = EFlightInputDevice::Gamepad;
		const TArray<FFlightDebugLine> Lines = FlightDebugText::Lines(
			T, P, FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector);
		TestEqual(TEXT("line count"), Lines.Num(), 10);
		if (Lines.Num() != 10)
		{
			return;
		}
		TestEqualSensitive(TEXT("rates"), Lines[4].Text, FString(TEXT("Rates R 4.0  P -5.0  Y 6.0 deg/s")));
		TestEqualSensitive(TEXT("throttle"), Lines[5].Text, FString(TEXT("Throttle [..........]  0%  Afterburner off  Auto-level off")));
		TestEqualSensitive(TEXT("model"), Lines[6].Text, FString(TEXT("Model roll -12.0  pitch 8.0 deg")));
		TestEqualSensitive(TEXT("free look"), Lines[7].Text, FString(TEXT("Free look on (30, -20 deg)")));
		TestEqualSensitive(TEXT("ground"), Lines[8].Text,
			FString::Printf(TEXT("Altitude 12.3 m  Landed yes  Last impact %.1f m/s"), P.ImpactWarnSpeed));
		TestEqualSensitive(TEXT("device"), Lines[9].Text, FString(TEXT("Device Gamepad")));
		TestEqual(TEXT("throttle colour without the afterburner"), Lines[5].Color, FColor::Green);
		TestEqual(TEXT("impact colour at the warn speed"), Lines[8].Color, FColor::Yellow);
	});

	It("colours the impact line by the impact speed", [this]()
	{
		const FFlightBodyParams P;
		const auto LinesAtImpact = [&P](float SpeedMs)
		{
			FFlightTelemetry T;
			T.bHasImpact = true;
			T.LastImpactMs = SpeedMs;
			return FlightDebugText::Lines(T, P, FVector::ZeroVector, FRotator::ZeroRotator, FVector::ZeroVector);
		};
		const TArray<FFlightDebugLine> Danger = LinesAtImpact(P.ImpactDangerSpeed);
		const TArray<FFlightDebugLine> Warn = LinesAtImpact(P.ImpactWarnSpeed);
		const TArray<FFlightDebugLine> Normal = LinesAtImpact(P.ImpactWarnSpeed * 0.5f);
		TestEqual(TEXT("danger line count"), Danger.Num(), 10);
		TestEqual(TEXT("warn line count"), Warn.Num(), 10);
		TestEqual(TEXT("normal line count"), Normal.Num(), 10);
		if (Danger.Num() != 10 || Warn.Num() != 10 || Normal.Num() != 10)
		{
			return;
		}
		TestEqual(TEXT("danger colour"), Danger[8].Color, FColor::Red);
		TestEqual(TEXT("warn colour"), Warn[8].Color, FColor::Yellow);
		TestEqual(TEXT("normal colour"), Normal[8].Color, FColor::Green);
	});

	It("draws the throttle bar in ten cells", [this]()
	{
		TestEqualSensitive(TEXT("half rounds to six cells"), FlightDebugText::Bar(0.55f), FString(TEXT("||||||....")));
		TestEqualSensitive(TEXT("clamps below zero"), FlightDebugText::Bar(-1.f), FString(TEXT("..........")));
		TestEqualSensitive(TEXT("clamps above one"), FlightDebugText::Bar(2.f), FString(TEXT("||||||||||")));
	});
}

#endif
