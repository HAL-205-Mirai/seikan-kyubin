#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"

#if WITH_DEV_AUTOMATION_TESTS
BEGIN_DEFINE_SPEC(FFlightChaseCameraLookAheadSpec, "FlightControl.Core.FlightChaseCamera.LookAhead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FFlightControlParams C;
	FFlightChaseCamera Chase;
	double Yaw = 0.0;
	double VelocityYaw = 0.0;
	float Dt = 1.f / 60.f;
	double Step(double NoseRate, double VelocityRate, double Speed = 6000.0, bool bSnap = false)
	{
		Yaw += NoseRate * Dt;
		VelocityYaw += VelocityRate * Dt;
		Chase.ShipVelocityCmS = FRotator(0, VelocityYaw, 0).Vector() * Speed;
		const FQuat View = Chase.Update(FVector::ZeroVector, FRotator(0, Yaw, 0).Vector(), FQuat::Identity, 0, Dt, bSnap, C);
		const FVector ToShip = -Chase.LocationCm.GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToShip | View.GetRightVector(), -1.0, 1.0)));
	}
	double Turn(int32 Steps, double NoseRate = 60, double VelocityRate = 60, double Speed = 6000)
	{
		double Offset = 0;
		for (int32 I = 0; I < Steps; ++I) Offset = Step(NoseRate, VelocityRate, Speed);
		return Offset;
	}
END_DEFINE_SPEC(FFlightChaseCameraLookAheadSpec)

void FFlightChaseCameraLookAheadSpec::Define()
{
	BeforeEach([this]() {
		C = FFlightControlParams(); Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Dt = 1.f/60.f;
		C.CameraLagSpeed = 0; C.CameraHeight = 0; C.CameraSpeedTiltDeg = 0;
		C.CameraLookLagSpeed = 10; C.CameraLookDamping = 0.6f; C.CameraLookMaxOffsetDeg = 12;
		C.CameraLookAheadSec = 0.28f; C.CameraLookAheadBuildRate = 3; C.CameraLookAheadReleaseRate = 10;
		Step(0, 0, 6000, true);
	});
	It("shows the ship inside the turn first", [this]() {
		double Peak = -100, PeakTime = 0, Cross = 0;
		for (int32 I = 1; I <= 30; ++I) { const double V = Step(60, 60); if (V > Peak) { Peak = V; PeakTime = I * Dt; } if (V < 0 && Cross == 0) Cross = I * Dt; }
		TestEqual(TEXT("peak"), Peak, 4.47, 0.3); TestEqual(TEXT("peak time"), PeakTime, 0.13, 0.03); TestEqual(TEXT("crossing"), Cross, 0.30, 0.03);
	});
	It("keeps the ship outside while the turn holds", [this]() { TestEqual(TEXT("offset"), Turn(180), -6.0, 0.2); });
	It("swings further out, then back to the centre, when the turn ends", [this]() {
		Turn(180); double Minimum = 100, Time = 0, Last = 0;
		for (int32 I = 1; I <= 120; ++I) { Last = Step(0, 0); if (Last < Minimum) { Minimum = Last; Time = 3 + I * Dt; } }
		TestEqual(TEXT("minimum"), Minimum, -10.58, 0.3); TestEqual(TEXT("minimum time"), Time, 3.12, 0.03); TestTrue(TEXT("centred"), FMath::Abs(Last) < 0.1);
	});
	It("matches the plain view lag with CameraLookAheadSec 0", [this]() { C.CameraLookAheadSec = 0; TestEqual(TEXT("offset"), Turn(180), 6.0, 0.1); });
	It("turns with the velocity's heading, or the nose's", [this]() {
		TestEqual(TEXT("velocity"), Turn(180, 90, 40), -2.15, 0.2);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; C.bCameraLookAheadFromVelocity = false; Step(0, 0, 6000, true);
		TestEqual(TEXT("nose"), Turn(180, 90, 40), -2.95, 0.2);
	});
	It("falls back to the nose under 2 m/s", [this]() {
		Chase = FFlightChaseCamera(); Step(0, 0, 100, true);
		TArray<double> Slow; for (int32 I = 0; I < 180; ++I) Slow.Add(Step(60, 0, 100));
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0;
		C.bCameraLookAheadFromVelocity = false; Step(0, 0, 100, true);
		double Worst = 0; for (int32 I = 0; I < 180; ++I) Worst = FMath::Max(Worst, FMath::Abs(Slow[I] - Step(60, 0, 100)));
		TestTrue(TEXT("nose fallback throughout"), Worst < 0.05);
	});
	It("does not swing when the heading source switches", [this]() {
		Chase = FFlightChaseCamera(); Yaw = 90; VelocityYaw = 0; Step(0, 0, 150, true);
		double Worst = 0; for (int32 I = 0; I < 30; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0, 300)));
		C.bCameraLookAheadFromVelocity = false; for (int32 I = 0; I < 30; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0, 300)));
		C.bCameraLookAheadFromVelocity = true; for (int32 I = 0; I < 30; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0, 300)));
		TestTrue(TEXT("no swing"), Worst < 0.05);
	});
	It("does not swing when the heading source switches mid-turn", [this]() {
		for (int32 Rate : {60, 30})
		{
			Dt = 1.f / Rate; Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0;
			Step(0, 0, 6000, true);
			const double Before = Turn(Rate * 3, 15, 15);
			double Worst = 0;
			for (int32 I = 0; I < Rate / 2; ++I)
				Worst = FMath::Max(Worst, FMath::Abs(Step(15, 15, 150) - Before));
			TestTrue(*FString::Printf(TEXT("offset changes less than one degree at %d Hz"), Rate), Worst < 1.0);
		}
	});
	It("eases the lead out while the heading source flips", [this]() {
		const double InitialOffset = Turn(180);
		const double InitialLead = Chase.LeadRate.Size();
		double Offset = InitialOffset;
		for (int32 I = 0; I < 30; ++I) Offset = Step(60, 60, I % 2 == 0 ? 150 : 250);
		TestTrue(TEXT("lead was built up"), InitialLead > 0.5);
		TestTrue(TEXT("lead decays below one percent"), Chase.LeadRate.Size() < InitialLead * 0.01);
		TestTrue(TEXT("offset returns toward plain lag"), FMath::Abs(Offset - 6.0) < FMath::Abs(InitialOffset - 6.0) * 0.5);
	});
	It("ignores a sudden velocity heading flip after a steady turn", [this]() {
		C.bCameraLookAheadFromVelocity = true; Chase=FFlightChaseCamera(); Step(0,0,6000,true); Turn(180,15,15);
		TArray<double> Control; for (int32 I=0; I<31; ++I) Control.Add(Step(15,15));
		Chase=FFlightChaseCamera(); Yaw=VelocityYaw=0; Step(0,0,6000,true); Turn(180,15,15); VelocityYaw += 90;
		double Worst = 0; for (int32 I=0; I<31; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(15,15)-Control[I]));
		TestTrue(TEXT("contact adds less than half a degree"), Worst < 0.5);
	});
	It("keeps the steady swing across frame rates", [this]() {
		double Result[3]; int32 Index=0;
		for (int32 Rate : {30,60,144}) { Dt=1.f/Rate; Chase=FFlightChaseCamera(); Yaw=VelocityYaw=0; Step(0,0,6000,true); Result[Index++]=Turn(Rate*3); }
		TestTrue(TEXT("30 and 60"), FMath::Abs(Result[0]-Result[1]) < .5);
		TestTrue(TEXT("144 and 60"), FMath::Abs(Result[2]-Result[1]) < .5);
	});
	It("leaves no swing after a snap", [this]() {
		Turn(90); TestEqual(TEXT("snap offset"), Step(0, 0, 6000, true), 0.0, 0.05); TestTrue(TEXT("zero lead"), Chase.LeadRate.IsNearlyZero());
		double Worst = 0; for (int32 I = 0; I < 60; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0))); TestTrue(TEXT("no residual"), Worst < 0.05);
	});
	It("has no swing while the inertia is blocked", [this]() { Turn(60); Chase.bInertiaBlocked = true; TestTrue(TEXT("centred"), FMath::Abs(Turn(30)) < 0.5); });
	It("ignores bCameraLookLeads while the look-ahead is on", [this]() {
		const double A = Turn(180); Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; C.bCameraLookLeads = true; Step(0, 0, 6000, true);
		TestEqual(TEXT("same offset"), Turn(180), A, 0.01);
	});
	It("commits heading and look history only on an effective update", [this]() {
		Turn(30); const FVector Heading = Chase.PreviousHeading, Target = Chase.PreviousLookTarget;
		const bool bSource = Chase.bPreviousHeadingFromVelocity;
		Chase.ShipVelocityCmS = FVector::ZeroVector;
		Chase.Update(FVector::ZeroVector, FVector::RightVector, FQuat::Identity, 0, 0, false, C);
		TestTrue(TEXT("heading held"), Chase.PreviousHeading.Equals(Heading));
		TestTrue(TEXT("target held"), Chase.PreviousLookTarget.Equals(Target));
		TestEqual(TEXT("source held"), Chase.bPreviousHeadingFromVelocity, bSource);
		Chase.Update(FVector::ZeroVector, FVector::RightVector, FQuat::Identity, 0, 0, true, C);
		TestTrue(TEXT("snap heading"), Chase.PreviousHeading.Equals(FVector::RightVector));
		TestFalse(TEXT("snap source"), Chase.bPreviousHeadingFromVelocity);
		TestTrue(TEXT("snap target"), Chase.PreviousLookTarget.Equals(FVector::RightVector));
	});
}
#endif
