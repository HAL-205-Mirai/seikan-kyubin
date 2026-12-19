#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"

#if WITH_DEV_AUTOMATION_TESTS
BEGIN_DEFINE_SPEC(FFlightChaseCameraLookAheadSpec, "FlightControl.Core.FlightChaseCamera.LookAhead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FFlightControlParams C;
	FFlightChaseCamera Chase;
	double Yaw = 0.0;
	double VelocityYaw = 0.0;
	double Pitch = 0.0;
	double VelocityPitch = 0.0;
	float Dt = 1.f / 60.f;
	double StepPitched(double NoseYawRate, double VelocityYawRate, double NosePitchRate, double VelocityPitchRate,
		double Speed = 6000.0, bool bSnap = false)
	{
		Yaw += NoseYawRate * Dt;
		VelocityYaw += VelocityYawRate * Dt;
		Pitch += NosePitchRate * Dt;
		VelocityPitch += VelocityPitchRate * Dt;
		Chase.ShipVelocityCmS = FRotator(VelocityPitch, VelocityYaw, 0).Vector() * Speed;
		const FQuat View = Chase.Update(FVector::ZeroVector, FRotator(Pitch, Yaw, 0).Vector(), FQuat::Identity, 0, Dt, bSnap, C);
		const FVector ToShip = -Chase.LocationCm.GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToShip | View.GetRightVector(), -1.0, 1.0)));
	}
	double Step(double NoseRate, double VelocityRate, double Speed = 6000.0, bool bSnap = false)
	{
		return StepPitched(NoseRate, VelocityRate, 0.0, 0.0, Speed, bSnap);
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
		C = FFlightControlParams(); Chase = FFlightChaseCamera(); Yaw = VelocityYaw = Pitch = VelocityPitch = 0; Dt = 1.f / 60.f;
		C.CameraLagSpeed = 0; C.CameraHeight = 0; C.CameraSpeedTiltDeg = 0;
		C.CameraLookLagSpeed = 10; C.CameraLookDamping = 1.f; C.CameraLookMaxOffsetDeg = 12;
		C.CameraLookAheadSec = 0.10f; C.CameraLookAheadBuildRate = 6; C.CameraLookAheadReleaseRate = 12;
		Step(0, 0, 6000, true);
	});
	It("shifts the ship smoothly to the outside without swinging inside first", [this]() {
		double Prev = 0.0;
		double MaxInside = -100.0;
		for (int32 I = 1; I <= 60; ++I)
		{
			const double V = Step(60, 60);
			MaxInside = FMath::Max(MaxInside, V);
			TestTrue(TEXT("moves monotonically outward"), V <= Prev + 1e-4);
			Prev = V;
		}
		TestTrue(TEXT("never swings inside"), MaxInside <= 0.01);
		TestEqual(TEXT("approaches steady offset"), Prev, -6.0, 0.2);
	});
	It("keeps the ship outside at turn rate times CameraLookAheadSec, capped at CameraLookMaxOffsetDeg", [this]() {
		TestEqual(TEXT("steady 0.10 s"), Turn(180), -6.0, 0.1);
		C.CameraLookAheadSec = 0.50f;
		TestEqual(TEXT("capped at 12 deg"), Turn(180), -12.0, 0.1);
	});
	It("returns monotonically to centre without bouncing when the turn ends, even at CameraLookAheadSec 0.5", [this]() {
		for (const float LookAheadSec : { 0.10f, 0.50f })
		{
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0;
			C.CameraLookAheadSec = LookAheadSec;
			Step(0, 0, 6000, true);
			const double Steady = Turn(180);
			double Prev = Steady;
			double Minimum = Steady;
			double Maximum = Steady;
			double At300Ms = 0.0;
			for (int32 I = 1; I <= 60; ++I)
			{
				const double V = Step(0, 0);
				Minimum = FMath::Min(Minimum, V);
				Maximum = FMath::Max(Maximum, V);
				TestTrue(*FString::Printf(TEXT("monotone return at Sec=%.2f step %d"), LookAheadSec, I), V >= Prev - 1e-4);
				if (I == 18) At300Ms = V;
				Prev = V;
			}
			TestTrue(*FString::Printf(TEXT("no outward bounce at Sec=%.2f"), LookAheadSec), Minimum >= Steady - 0.05);
			TestTrue(*FString::Printf(TEXT("no inward overshoot at Sec=%.2f"), LookAheadSec), Maximum <= 0.05);
			TestTrue(*FString::Printf(TEXT("centred after 1 s at Sec=%.2f"), LookAheadSec), FMath::Abs(Prev) < 0.05);
			if (LookAheadSec <= 0.11f)
			{
				TestTrue(TEXT("under 0.5 deg within 0.3 s"), FMath::Abs(At300Ms) < 0.5);
			}
		}
	});
	It("matches the plain view lag with CameraLookAheadSec 0", [this]() {
		C.CameraLookAheadSec = 0; C.CameraLookDamping = 0.6f;
		TestEqual(TEXT("offset"), Turn(180), 6.0, 0.1);
	});
	It("turns with the velocity's heading, or the nose's", [this]() {
		TestEqual(TEXT("velocity"), Turn(180, 90, 40), -4.0, 0.15);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; C.bCameraLookAheadFromVelocity = false; Step(0, 0, 6000, true);
		TestEqual(TEXT("nose"), Turn(180, 90, 40), -9.0, 0.15);
	});
	It("returns monotonically after a drift release following the nose, but jerks out following the velocity", [this]() {
		struct FDriftRelease { double Steady = 0.0, Minimum = 0.0, Maximum = 0.0, Last = 0.0; bool bMonotone = true; };
		const auto Release = [this](bool bFromVelocity)
		{
			FDriftRelease Result;
			C.bCameraLookAheadFromVelocity = bFromVelocity;
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 4000, true);
			// Drift: nose at 90 deg/s, velocity at 40 deg/s, building ~83 deg of slip.
			double NoseRate = 90.0;
			for (int32 I = 0; I < 100; ++I) Result.Steady = Step(NoseRate, 40.0, 4000.0);
			Result.Minimum = Result.Maximum = Result.Last = Result.Steady;
			// Release handbrake and stick: the nose slows at 5/s while the velocity swings onto it at AlignGain 8/s.
			const double AlignAlpha = 1.0 - FMath::Exp(-8.0 * Dt);
			for (int32 I = 1; I <= 60; ++I)
			{
				NoseRate = FMath::Max(0.0, NoseRate - FMath::Min(720.0, 5.0 * NoseRate) * Dt);
				const double VelRate = (Yaw - VelocityYaw) * AlignAlpha / Dt;
				const double V = Step(NoseRate, VelRate, 6000.0);
				Result.Minimum = FMath::Min(Result.Minimum, V);
				Result.Maximum = FMath::Max(Result.Maximum, V);
				Result.bMonotone &= V >= Result.Last - 1e-4;
				Result.Last = V;
			}
			return Result;
		};
		const FDriftRelease Nose = Release(false);
		const FDriftRelease Velocity = Release(true);
		TestTrue(TEXT("nose: monotone drift release"), Nose.bMonotone);
		TestTrue(TEXT("nose: no outward jerk on drift release"), Nose.Minimum >= Nose.Steady - 0.05);
		TestTrue(TEXT("nose: no inward overshoot on drift release"), Nose.Maximum <= 0.05);
		TestTrue(TEXT("nose: settled near centre"), FMath::Abs(Nose.Last) < 0.3);
		TestFalse(TEXT("velocity: not monotone"), Velocity.bMonotone);
		TestTrue(TEXT("velocity: swings further out after the release"), Velocity.Minimum < Velocity.Steady - 4.0);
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
	It("does not lead from rest when the slower heading switches to the velocity or back", [this]() {
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			// Both headings, then the velocity alone: a fixed 4 deg gap between nose and velocity, neither turning.
			C.bCameraLookAheadSlowerHeading = true; C.bCameraLookAheadFromVelocity = true;
			Chase = FFlightChaseCamera(); Yaw = 4.0; VelocityYaw = 0.0;
			Step(0, 0, 6000, true);
			C.bCameraLookAheadSlowerHeading = false;
			double Worst = 0.0;
			for (int32 I = 0; I < Rate / 2; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0, 6000)));
			TestTrue(*FString::Printf(TEXT("both to velocity: no lead from rest at %d Hz (worst %.4f deg)"), Rate, Worst), Worst < 0.05);

			// The velocity alone, then both headings: the same fixed gap, neither turning.
			C.bCameraLookAheadSlowerHeading = false; C.bCameraLookAheadFromVelocity = true;
			Chase = FFlightChaseCamera(); Yaw = 4.0; VelocityYaw = 0.0;
			Step(0, 0, 6000, true);
			C.bCameraLookAheadSlowerHeading = true;
			Worst = 0.0;
			for (int32 I = 0; I < Rate / 2; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0, 6000)));
			TestTrue(*FString::Printf(TEXT("velocity to both: no lead from rest at %d Hz (worst %.4f deg)"), Rate, Worst), Worst < 0.05);
		}
	});
	It("decays at the release rate on the source switch from an established turn", [this]() {
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			const double ReleaseKeep = FMath::Exp(-C.CameraLookAheadReleaseRate * static_cast<double>(Dt));
			for (int32 Switch = 0; Switch < 2; ++Switch)
			{
				// A right turn at 60 deg/s with a fixed 4 deg gap: both headings, then the velocity alone (Switch 0); the
				// velocity alone, then both headings (Switch 1).
				C.bCameraLookAheadSlowerHeading = Switch == 0; C.bCameraLookAheadFromVelocity = true;
				Chase = FFlightChaseCamera(); Yaw = 4.0; VelocityYaw = 0.0;
				Step(0, 0, 6000, true);
				const double Before = Turn(Rate * 3 / 2, 60, 60);
				C.bCameraLookAheadSlowerHeading = Switch == 1;
				const double After = Step(60, 60, 6000);
				const FString What = FString::Printf(TEXT("%s at %d Hz"), Switch == 0 ? TEXT("both to velocity") : TEXT("velocity to both"), Rate);
				TestEqual(*(What + TEXT(": steady turn offset")), Before, -6.0, 0.05);
				TestEqual(*(What + TEXT(": the switch step decays at the release rate")), After, Before * ReleaseKeep, 0.02);
			}
		}
	});
	It("eases the lead out to centre while the heading source flips", [this]() {
		const double InitialOffset = Turn(180);
		const double InitialLead = Chase.LeadRate.Size();
		double Offset = InitialOffset;
		for (int32 I = 0; I < 30; ++I) Offset = Step(60, 60, I % 2 == 0 ? 150 : 250);
		TestTrue(TEXT("lead was built up"), InitialLead > 0.5);
		TestTrue(TEXT("lead decays below one percent"), Chase.LeadRate.Size() < InitialLead * 0.01);
		TestTrue(TEXT("offset returns to centre"), FMath::Abs(Offset) < 0.1);
	});
	It("ignores a sudden velocity heading flip after a steady turn", [this]() {
		C.bCameraLookAheadFromVelocity = true; Chase = FFlightChaseCamera(); Step(0, 0, 6000, true); Turn(180, 15, 15);
		TArray<double> Control; for (int32 I = 0; I < 31; ++I) Control.Add(Step(15, 15));
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true); Turn(180, 15, 15); VelocityYaw += 90;
		double Worst = 0; for (int32 I = 0; I < 31; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(15, 15) - Control[I]));
		TestTrue(TEXT("contact adds less than half a degree"), Worst < 0.5);
	});
	It("turns with the slower of the nose's and the velocity's turns with bCameraLookAheadSlowerHeading", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		TestEqual(TEXT("velocity slower"), Turn(180, 90, 40), -4.0, 0.15);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
		TestEqual(TEXT("nose slower"), Turn(180, 30, 50), -3.0, 0.15);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
		TestEqual(TEXT("opposite turns look straight"), Turn(180, 60, -20), 0.0, 0.05);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; C.bCameraLookAheadFromVelocity = false; Step(0, 0, 6000, true);
		TestEqual(TEXT("overrides bCameraLookAheadFromVelocity"), Turn(180, 90, 40), -4.0, 0.15);
	});
	It("keeps turning with the nose through a sudden velocity heading flip with the slower heading", [this]() {
		C.bCameraLookAheadSlowerHeading = true; Chase = FFlightChaseCamera(); Step(0, 0, 6000, true); Turn(180, 15, 15);
		TArray<double> Control; for (int32 I = 0; I < 31; ++I) Control.Add(Step(15, 15));
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true); Turn(180, 15, 15); VelocityYaw += 90;
		double Worst = 0; for (int32 I = 0; I < 31; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(15, 15) - Control[I]));
		TestTrue(TEXT("contact adds less than half a degree"), Worst < 0.5);
	});
	It("holds the look-ahead through a velocity dropout when the drift arc matches it", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			const double PreDropout = Turn(Rate * 3, 60, 60);
			Chase.DriftArcRateDegS = 60.0;
			double Worst = 0.0;
			for (int32 I = 0; I < Rate / 2; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(120, 2) - PreDropout));
			TestTrue(*FString::Printf(TEXT("held within 0.05 deg at %d Hz"), Rate), Worst < 0.05);

			// Control: without the drift arc the path collapse drains the look-ahead.
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			const double ControlPre = Turn(Rate * 3, 60, 60);
			double ControlEnd = ControlPre;
			for (int32 I = 0; I < Rate / 2; ++I) ControlEnd = Step(120, 2);
			TestTrue(*FString::Printf(TEXT("drains without the arc at %d Hz"), Rate), ControlEnd - ControlPre > 1.0);
		}
	});
	It("eases the look-ahead down monotonically to a wider drift arc", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			double Last = Turn(Rate * 3, 60, 60);
			Chase.DriftArcRateDegS = 35.0;
			double MaxReversal = 0.0;
			double Shallowest = Last;
			for (int32 I = 0; I < Rate / 2; ++I)
			{
				const double V = Step(90, 2);
				MaxReversal = FMath::Max(MaxReversal, Shallowest - V);
				Shallowest = FMath::Max(Shallowest, V);
				Last = V;
			}
			TestTrue(*FString::Printf(TEXT("moves monotonically at %d Hz"), Rate), MaxReversal < 0.02);
			TestTrue(*FString::Printf(TEXT("never shallower than the arc offset at %d Hz"), Rate), Shallowest <= -3.5 + 0.05);
			TestEqual(*FString::Printf(TEXT("settles at the 35 deg/s offset at %d Hz"), Rate), Last, -3.5, 0.05);
		}
	});
	It("caps the look-ahead at the drift arc when the measured turn surges past it", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			Chase.DriftArcRateDegS = 35.0;
			double Offset = 0.0;
			for (int32 I = 0; I < Rate * 3 / 2; ++I) Offset = Step(130, 90);
			TestEqual(*FString::Printf(TEXT("capped at the 35 deg/s offset at %d Hz"), Rate), Offset, -3.5, 0.05);

			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			double Control = 0.0;
			for (int32 I = 0; I < Rate * 3 / 2; ++I) Control = Step(130, 90);
			TestEqual(*FString::Printf(TEXT("unbounded settles at the 90 deg/s offset at %d Hz"), Rate), Control, -9.0, 0.05);
		}
	});
	It("leaves the single-sample fallback unclamped by the drift arc", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			TArray<double> ArcOffsets, ControlOffsets;
			for (int32 Run = 0; Run < 2; ++Run)
			{
				Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true); Turn(180, 15, 15);
				VelocityYaw += 90;
				Chase.DriftArcRateDegS = Run == 0 ? 0.0 : 60.0;
				TArray<double>& Out = Run == 0 ? ControlOffsets : ArcOffsets;
				for (int32 I = 0; I < 31; ++I) Out.Add(Step(15, 15));
			}
			double Worst = 0.0;
			for (int32 I = 0; I < 31; ++I) Worst = FMath::Max(Worst, FMath::Abs(ArcOffsets[I] - ControlOffsets[I]));
			TestTrue(*FString::Printf(TEXT("existing flip matches arc 0 at %d Hz"), Rate), Worst < 1e-6);

			// From straight, the velocity sample jumps while the nose turns: the nose alone stays unclamped, where
			// both samples valid would cap the surge at the arc.
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			Chase.DriftArcRateDegS = 35.0;
			VelocityYaw += 90;
			const double FlipBounded = Step(90, 0);
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			VelocityYaw += 90;
			const double FlipUnbounded = Step(90, 0);
			TestTrue(*FString::Printf(TEXT("rejected sample stays unclamped at %d Hz"), Rate), FMath::Abs(FlipBounded - FlipUnbounded) < 1e-6);
			Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
			Chase.DriftArcRateDegS = 35.0;
			const double BothValid = Step(90, 90);
			TestTrue(*FString::Printf(TEXT("both samples valid cap the surge at %d Hz"), Rate), FMath::Abs(FlipBounded) > FMath::Abs(BothValid) * 1.5);
		}
	});
	It("projects the drift arc onto the nose's world-yaw axis and keeps the pitch rate", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			const int32 Steps = Rate * 3 / 2;
			const auto PitchedTurn = [this, Steps](double PitchDeg, double YawRate, double ArcDegS)
			{
				Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Pitch = VelocityPitch = PitchDeg;
				StepPitched(0, 0, 0, 0, 6000.0, true);
				Chase.DriftArcRateDegS = ArcDegS;
				double Offset = 0.0;
				for (int32 I = 0; I < Steps; ++I) Offset = StepPitched(YawRate, YawRate, 0, 0);
				return Offset;
			};
			const double PitchedArc = PitchedTurn(60.0, 60.0, 45.0);
			const double PitchedRef = PitchedTurn(60.0, 45.0, 0.0);
			const double PitchedUnbounded = PitchedTurn(60.0, 60.0, 0.0);
			TestEqual(*FString::Printf(TEXT("pitched ceiling matches the 45 deg/s pitched turn at %d Hz"), Rate), PitchedArc, PitchedRef, 0.05);
			TestTrue(*FString::Printf(TEXT("unprojected ceiling would not bite at %d Hz"), Rate), FMath::Abs(PitchedUnbounded - PitchedArc) > 0.5);

			// A pure pitch rate added on top is kept: the bound moves only the lead's world-yaw component.
			const auto PitchStep = [this](double ArcDegS, FVector& OutLead)
			{
				Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Pitch = VelocityPitch = 60.0;
				StepPitched(0, 0, 0, 0, 6000.0, true);
				Chase.DriftArcRateDegS = ArcDegS;
				StepPitched(60.0, 60.0, 20.0, 20.0);
				OutLead = Chase.LeadRate;
			};
			FVector ArcLead, FreeLead;
			PitchStep(45.0, ArcLead);
			PitchStep(0.0, FreeLead);
			const FVector PitchNose = FRotator(Pitch, Yaw, 0).Vector();
			const FVector YawAxis = (FVector::UpVector - (FVector::UpVector | PitchNose) * PitchNose).GetSafeNormal();
			const FVector LeadDelta = ArcLead - FreeLead;
			TestTrue(*FString::Printf(TEXT("off-axis lead unchanged by the bound at %d Hz"), Rate),
				(LeadDelta - YawAxis * (LeadDelta | YawAxis)).Size() < 1e-9);
			const double StepAlpha = 1.0 - FMath::Exp(-6.0 * static_cast<double>(Dt));
			const FVector ArcOffAxis = ArcLead - YawAxis * (ArcLead | YawAxis);
			TestEqual(*FString::Printf(TEXT("pitch rate kept at %d Hz"), Rate), FMath::RadiansToDegrees(ArcOffAxis.Size()),
				20.0 * StepAlpha, 0.05 * 20.0 * StepAlpha);
			TestEqual(*FString::Printf(TEXT("yaw surge capped at the projected arc at %d Hz"), Rate),
				FMath::RadiansToDegrees(ArcLead | YawAxis), 22.5 * StepAlpha, 0.05 * 22.5 * StepAlpha);
		}
	});
	It("leaves a lead turning the other way unchanged when the drift arc is on the opposite side", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate;
			TArray<double> ArcOffsets, ControlOffsets;
			for (int32 Run = 0; Run < 2; ++Run)
			{
				Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true);
				Turn(Rate * 3, -60, -60);
				Chase.DriftArcRateDegS = Run == 0 ? 0.0 : 60.0;
				TArray<double>& Out = Run == 0 ? ControlOffsets : ArcOffsets;
				for (int32 I = 0; I < Rate / 2; ++I) Out.Add(Step(-120, -2));
			}
			double Worst = 0.0;
			for (int32 I = 0; I < Rate / 2; ++I) Worst = FMath::Max(Worst, FMath::Abs(ArcOffsets[I] - ControlOffsets[I]));
			TestTrue(*FString::Printf(TEXT("left dropout matches arc 0 at %d Hz"), Rate), Worst < 1e-6);
		}
	});
	It("keeps the steady swing across frame rates", [this]() {
		double Result[3]; int32 Index = 0;
		for (int32 Rate : {30, 60, 144}) { Dt = 1.f / Rate; Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true); Result[Index++] = Turn(Rate * 3); }
		TestTrue(TEXT("30 and 60"), FMath::Abs(Result[0] - Result[1]) < 0.5);
		TestTrue(TEXT("144 and 60"), FMath::Abs(Result[2] - Result[1]) < 0.5);
	});
	It("returns to centre the same way across frame rates", [this]() {
		double At[3][2] = {}; int32 Index = 0;
		for (int32 Rate : {30, 60, 144})
		{
			Dt = 1.f / Rate; Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0; Step(0, 0, 6000, true); Turn(Rate * 3);
			for (int32 I = 1; I <= Rate / 3; ++I)
			{
				const double V = Step(0, 0);
				if (I == Rate / 6) At[Index][0] = V;
				if (I == Rate / 3) At[Index][1] = V;
			}
			++Index;
		}
		for (int32 T = 0; T < 2; ++T)
		{
			TestTrue(*FString::Printf(TEXT("30 and 60 Hz at %d/6 s"), T + 1), FMath::Abs(At[0][T] - At[1][T]) < 0.05);
			TestTrue(*FString::Printf(TEXT("144 and 60 Hz at %d/6 s"), T + 1), FMath::Abs(At[2][T] - At[1][T]) < 0.05);
		}
	});
	It("leaves no swing after a snap", [this]() {
		Turn(90); TestEqual(TEXT("snap offset"), Step(0, 0, 6000, true), 0.0, 0.05); TestTrue(TEXT("zero lead"), Chase.LeadRate.IsNearlyZero());
		double Worst = 0; for (int32 I = 0; I < 60; ++I) Worst = FMath::Max(Worst, FMath::Abs(Step(0, 0))); TestTrue(TEXT("no residual"), Worst < 0.05);
	});
	It("eases straight back to centre from the first frame while inertia is blocked", [this]() {
		const double Before = Turn(180);
		Chase.bInertiaBlocked = true;
		const double First = Step(60, 60);
		TestTrue(TEXT("shrinks on the first blocked step"), FMath::Abs(First) < FMath::Abs(Before) - 0.3);
		TestTrue(TEXT("centred"), FMath::Abs(Turn(30)) < 0.2);
	});
	It("ignores bCameraLookLeads and CameraLookDamping while the look-ahead is on", [this]() {
		const double A = Turn(180);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0;
		C.bCameraLookLeads = true; C.CameraLookDamping = 0.2f;
		Step(0, 0, 6000, true);
		TestEqual(TEXT("same offset"), Turn(180), A, 0.01);
	});
	It("stays centred when CameraLookLagSpeed or CameraLookMaxOffsetDeg is 0", [this]() {
		C.CameraLookLagSpeed = 0;
		TestEqual(TEXT("zero lag speed"), Turn(60), 0.0, 0.01);
		Chase = FFlightChaseCamera(); Yaw = VelocityYaw = 0;
		C.CameraLookLagSpeed = 10; C.CameraLookMaxOffsetDeg = 0;
		Step(0, 0, 6000, true);
		TestEqual(TEXT("zero max offset"), Turn(60), 0.0, 0.01);
	});
	It("commits heading and look history only on an effective update", [this]() {
		C.bCameraLookAheadSlowerHeading = true;
		Turn(30); const FVector Heading = Chase.PreviousHeading, Target = Chase.PreviousLookTarget;
		const bool bSource = Chase.bPreviousHeadingFromVelocity;
		const bool bSlowerSource = Chase.bPreviousHeadingSlower;
		TestTrue(TEXT("both headings were the source"), bSource && bSlowerSource);
		Chase.ShipVelocityCmS = FVector::ZeroVector;
		Chase.Update(FVector::ZeroVector, FVector::RightVector, FQuat::Identity, 0, 0, false, C);
		TestTrue(TEXT("heading held"), Chase.PreviousHeading.Equals(Heading));
		TestTrue(TEXT("target held"), Chase.PreviousLookTarget.Equals(Target));
		TestEqual(TEXT("source held"), Chase.bPreviousHeadingFromVelocity, bSource);
		TestEqual(TEXT("slower source held"), Chase.bPreviousHeadingSlower, bSlowerSource);
		Chase.Update(FVector::ZeroVector, FVector::RightVector, FQuat::Identity, 0, 0, true, C);
		TestTrue(TEXT("snap heading"), Chase.PreviousHeading.Equals(FVector::RightVector));
		TestFalse(TEXT("snap source"), Chase.bPreviousHeadingFromVelocity);
		TestFalse(TEXT("snap slower source"), Chase.bPreviousHeadingSlower);
		TestTrue(TEXT("snap target"), Chase.PreviousLookTarget.Equals(FVector::RightVector));
	});
}
#endif
