#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"
#include "FlightControlParams.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightChaseCameraSpec, "FlightControl.Core.FlightChaseCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;

	/** The angle between two directions, deg. */
	static double AngleDeg(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal() | B.GetSafeNormal(), -1.0, 1.0)));
	}

	/** A free look at the turntable angles: yaw X, pitch Y (the way FlightLookMath builds it under its limits). */
	static FQuat Look(double X, double Y)
	{
		return FRotator(Y, X, 0.0).Quaternion();
	}

	/** A rotation's rotation vector, deg: its axis times its angle, the angle within 180. */
	static FVector RotationVectorDeg(FQuat Q)
	{
		if (Q.W < 0.0)
		{
			Q = FQuat(-Q.X, -Q.Y, -Q.Z, -Q.W);
		}
		const FVector Vector(Q.X, Q.Y, Q.Z);
		const double HalfSine = Vector.Size();
		return HalfSine > 0.0 ? Vector * (FMath::RadiansToDegrees(2.0 * FMath::Atan2(HalfSine, Q.W)) / HalfSine) : FVector::ZeroVector;
	}

	/** The afterburner's top speed with the plugin defaults (120 x 1.8), m/s. */
	static constexpr double TopAfterburnerMs = 216.0;

END_DEFINE_SPEC(FFlightChaseCameraSpec)

void FFlightChaseCameraSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
	});

	It("puts the camera ArmLength behind and CameraHeight above a level ship on its first update", [this]()
	{
		FFlightChaseCamera Chase;
		const FVector Ship(1000.0, 2000.0, 300.0);
		Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, 1.f / 60.f, false, C);
		TestTrue(*FString::Printf(TEXT("14 m back, 2.5 m up: %s"), *(Chase.LocationCm - Ship).ToString()),
			(Chase.LocationCm - Ship).Equals(FVector(-1400.0, 0.0, 250.0), 1e-3));
		TestTrue(TEXT("started"), Chase.bStarted);
	});

	It("pitches the boom with the nose and keeps the height on the boom's own up axis", [this]()
	{
		// Nose 30 deg up: back 14 m along it, up 2.5 m along its up axis.
		const FVector Nose = FRotator(30.0, 0.0, 0.0).Vector();
		const FRotator Boom = FFlightChaseCamera::BoomRotation(Nose);
		TestEqual(TEXT("boom pitch"), Boom.Pitch, 30.0, 1e-6);
		TestEqual(TEXT("boom roll"), Boom.Roll, 0.0, 1e-9);
		const FVector Offset = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, Boom, C);
		const double S = FMath::Sin(FMath::DegreesToRadians(30.0));
		const double Co = FMath::Cos(FMath::DegreesToRadians(30.0));
		const FVector Expected = -FVector(Co, 0.0, S) * 1400.0 + FVector(-S, 0.0, Co) * 250.0;
		TestTrue(*FString::Printf(TEXT("pitched boom point %s, expected %s"), *Offset.ToString(), *Expected.ToString()),
			Offset.Equals(Expected, 1e-3));
	});

	It("keeps the nose's boom within 89 deg of level", [this]()
	{
		TestEqual(TEXT("a nose straight up"), FFlightChaseCamera::BoomRotation(FVector::UpVector).Pitch, 89.0, 1e-6);
		TestEqual(TEXT("a nose straight down"), FFlightChaseCamera::BoomRotation(-FVector::UpVector).Pitch, -89.0, 1e-6);
	});

	It("turns the camera about the ship the way the free look turns the spring arm (yaw + X, pitch + Y), at any angle", [this]()
	{
		const FRotator Boom = FFlightChaseCamera::BoomRotation(FVector::ForwardVector);
		const FVector Rest = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, Boom, C);
		const auto Expect = [this, &Boom, &Rest](const TCHAR* What, double X, double Y, const FVector& Want)
		{
			const FVector Got = FFlightChaseCamera::FreeLookTurn(Boom, Look(X, Y)).RotateVector(Rest);
			TestTrue(*FString::Printf(TEXT("%s: %s, expected %s"), What, *Got.ToString(), *Want.ToString()), Got.Equals(Want, 1e-3));
		};
		Expect(TEXT("no free look"), 0.0, 0.0, FVector(-1400.0, 0.0, 250.0));
		Expect(TEXT("looking right puts the camera on the left"), 90.0, 0.0, FVector(0.0, -1400.0, 250.0));
		Expect(TEXT("looking back puts it in front"), 180.0, 0.0, FVector(1400.0, 0.0, 250.0));
		Expect(TEXT("a full turn is no turn"), 360.0, 0.0, FVector(-1400.0, 0.0, 250.0));
		Expect(TEXT("looking straight up puts it below"), 0.0, 90.0, FVector(-250.0, 0.0, -1400.0));
		Expect(TEXT("over the top it is in front, upside down"), 0.0, 180.0, FVector(1400.0, 0.0, -250.0));
	});

	It("swings the camera on its sphere about the ship however fast the free look turns, the lag untouched", [this]()
	{
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 120.f;
		const FVector Ship(500.0, -300.0, 200.0);
		Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		const double Radius = FVector(-1400.0, 0.0, 250.0).Size();
		double WorstDistance = 0.0;
		double WorstOffAxis = 0.0;
		// Half a turn in 0.1 s: a hard mouse flick.
		for (int32 Step = 1; Step <= 12; ++Step)
		{
			const FQuat View = Chase.Update(Ship, FVector::ForwardVector, Look(15.0 * Step, 0.0), 0.0, Dt, false, C);
			WorstDistance = FMath::Max(WorstDistance, FMath::Abs((Chase.CameraLocationCm - Ship).Size() - Radius));
			WorstOffAxis = FMath::Max(WorstOffAxis, AngleDeg(View.GetForwardVector(), Ship - Chase.CameraLocationCm));
		}
		TestEqual(TEXT("never off its sphere, cm"), WorstDistance, 0.0, 1e-3);
		TestEqual(TEXT("the ship stays dead centre, deg"), WorstOffAxis, 0.0, 1e-3);
		TestTrue(*FString::Printf(TEXT("in front after half a turn: %s"), *(Chase.CameraLocationCm - Ship).ToString()),
			(Chase.CameraLocationCm - Ship).Equals(FVector(1400.0, 0.0, 250.0), 1e-3));
		TestTrue(*FString::Printf(TEXT("the lag never saw the free look: %s"), *(Chase.LocationCm - Ship).ToString()),
			(Chase.LocationCm - Ship).Equals(FVector(-1400.0, 0.0, 250.0), 1e-3));
	});

	It("goes over the top and all the way round with no jump, upside down past the top, the ship centred", [this]()
	{
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 120.f;
		FQuat View = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		FVector LastLocation = Chase.CameraLocationCm;
		FVector LastRight = View.GetRightVector();
		double WorstStep = 0.0;
		double WorstTurn = 0.0;
		double WorstOffAxis = 0.0;
		for (int32 Degree = 1; Degree <= 360; ++Degree)
		{
			View = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, Look(0.0, Degree), 0.0, Dt, false, C);
			WorstStep = FMath::Max(WorstStep, (Chase.CameraLocationCm - LastLocation).Size());
			WorstTurn = FMath::Max(WorstTurn, AngleDeg(View.GetRightVector(), LastRight));
			WorstOffAxis = FMath::Max(WorstOffAxis, AngleDeg(View.GetForwardVector(), -Chase.CameraLocationCm));
			if (Degree == 180)
			{
				TestTrue(TEXT("upside down over the top"), View.GetUpVector().Z < 0.0);
			}
			LastLocation = Chase.CameraLocationCm;
			LastRight = View.GetRightVector();
		}
		// A degree of a 14.22 m sphere is 24.8 cm; a pure pitch turns the view about its own right, which stays put.
		TestTrue(*FString::Printf(TEXT("no jump: the worst step is %.2f cm"), WorstStep), WorstStep < 25.0);
		TestTrue(*FString::Printf(TEXT("no flip: the view's right turned at most %.4f deg a step"), WorstTurn), WorstTurn < 1e-2);
		TestEqual(TEXT("on the ship all the way round, deg"), WorstOffAxis, 0.0, 1e-3);
		TestTrue(*FString::Printf(TEXT("back behind after a full turn: %s"), *Chase.CameraLocationCm.ToString()),
			Chase.CameraLocationCm.Equals(FVector(-1400.0, 0.0, 250.0), 1e-2));
	});

	It("keeps the horizon level while the ship turns under a pitched free look, all of it lagged", [this]()
	{
		// The nose turns at 60 deg/s for a second; the free look holds 60 deg up. The turn is about the lagged view's own
		// level right, so the picture never tilts, and the lag follows the ship exactly as it does with no free look.
		FFlightChaseCamera Chase;
		FFlightChaseCamera Twin;
		C.CameraLookLagSpeed = 12.f;
		C.CameraLookMaxOffsetDeg = 8.f;
		C.CameraPositionDamping = 0.6f;
		const float Dt = 1.f / 120.f;
		double WorstTilt = 0.0;
		for (int32 Step = 0; Step <= 120; ++Step)
		{
			const FVector Nose = FRotator(0.0, 60.0 * Step * Dt, 0.0).Vector();
			const FVector Ship = FVector(6000.0 * Step * Dt, 0.0, 0.0);
			const FQuat View = Chase.Update(Ship, Nose, Look(0.0, 60.0), 40.0, Dt, false, C);
			Twin.Update(Ship, Nose, FQuat::Identity, 40.0, Dt, false, C);
			WorstTilt = FMath::Max(WorstTilt, FMath::Abs(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(View.GetRightVector().Z, -1.0, 1.0)))));
		}
		TestTrue(*FString::Printf(TEXT("the horizon stays level: worst tilt %.4f deg"), WorstTilt), WorstTilt < 1e-3);
		TestTrue(*FString::Printf(TEXT("the lag is the twin's: %s vs %s"), *Chase.LocationCm.ToString(), *Twin.LocationCm.ToString()),
			Chase.LocationCm.Equals(Twin.LocationCm, 1e-6));
	});

	It("pans the picture about its own up with the ship climbing or diving, as it does flying level", [this]()
	{
		// A degree of yaw free look from centre, the nose pitched (and turned 25 deg off +X). The turn's frame follows the
		// lagged boom's pitch, so the view turns about the boom's up: the picture pans, and turns about its middle only by
		// the camera's own look down at the ship, atan(2.5 / 14) here, the same share as flying level.
		const double LookDownDeg = FMath::RadiansToDegrees(FMath::Atan2(250.0, 1400.0));
		for (const double NosePitch : { 0.0, 30.0, 50.0, 70.0, -70.0 })
		{
			FFlightChaseCamera Chase;
			const FVector Nose = FRotator(NosePitch, 25.0, 0.0).Vector();
			const FQuat Centred = Chase.Update(FVector::ZeroVector, Nose, FQuat::Identity, 0.0, 1.f / 120.f, true, C);
			const FQuat Turned = Chase.Update(FVector::ZeroVector, Nose, Look(1.0, 0.0), 0.0, 1.f / 120.f, false, C);
			const FVector Turn = RotationVectorDeg(Turned * Centred.Inverse());
			const double Spin = FMath::Abs(Turn | Centred.GetForwardVector()) / Turn.Size();
			const double Pan = (Turn | Centred.GetUpVector()) / Turn.Size();
			TestEqual(*FString::Printf(TEXT("nose %.0f: the input's degree"), NosePitch), Turn.Size(), 1.0, 1e-6);
			TestEqual(*FString::Printf(TEXT("nose %.0f: turns about its middle only by the look down"), NosePitch), Spin,
				FMath::Sin(FMath::DegreesToRadians(LookDownDeg)), 1e-3);
			TestEqual(*FString::Printf(TEXT("nose %.0f: the rest pans"), NosePitch), Pan, FMath::Cos(FMath::DegreesToRadians(LookDownDeg)), 1e-3);
		}
	});

	It("looks down over the top and turns round above the ship with no flip", [this]()
	{
		// Looking down 80 deg puts the camera right over the ship (the height adds the other 10 deg); 100 takes it past the
		// top. The view's right never flips going over, then turns with the yaw, a degree a step, round the top.
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 120.f;
		FQuat View = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		FVector LastLocation = Chase.CameraLocationCm;
		FVector LastRight = View.GetRightVector();
		double WorstStep = 0.0;
		double WorstOverTurn = 0.0;
		double WorstRoundTurn = 0.0;
		double WorstOffAxis = 0.0;
		const auto Step = [&](const FQuat& FreeLook, double& WorstTurn)
		{
			View = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FreeLook, 0.0, Dt, false, C);
			WorstStep = FMath::Max(WorstStep, (Chase.CameraLocationCm - LastLocation).Size());
			WorstTurn = FMath::Max(WorstTurn, AngleDeg(View.GetRightVector(), LastRight));
			WorstOffAxis = FMath::Max(WorstOffAxis, AngleDeg(View.GetForwardVector(), -Chase.CameraLocationCm));
			LastLocation = Chase.CameraLocationCm;
			LastRight = View.GetRightVector();
		};
		for (int32 Degree = 1; Degree <= 100; ++Degree)
		{
			Step(Look(0.0, -Degree), WorstOverTurn);
		}
		TestTrue(*FString::Printf(TEXT("past the top, in front: %s"), *Chase.CameraLocationCm.ToString()),
			Chase.CameraLocationCm.X > 0.0 && Chase.CameraLocationCm.Z > 1000.0);
		for (int32 Degree = 1; Degree <= 360; ++Degree)
		{
			Step(Look(Degree, -100.0), WorstRoundTurn);
		}
		TestTrue(*FString::Printf(TEXT("no jump: the worst step is %.2f cm"), WorstStep), WorstStep < 25.0);
		TestTrue(*FString::Printf(TEXT("no flip over the top: the view's right turned at most %.4f deg a step"), WorstOverTurn), WorstOverTurn < 1e-2);
		TestTrue(*FString::Printf(TEXT("no flip round the top: the view's right turned at most %.3f deg a step"), WorstRoundTurn), WorstRoundTurn < 1.01);
		TestEqual(TEXT("on the ship all the way, deg"), WorstOffAxis, 0.0, 1e-3);
	});

	It("follows a moving boom point by 1 - e^(-CameraLagSpeed x Dt) per step", [this]()
	{
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 60.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		Chase.Update(FVector(100.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		const double Expected = -1400.0 + 100.0 * (1.0 - FMath::Exp(-10.0 * Dt));
		TestEqual(TEXT("one step after a 1 m move"), Chase.LocationCm.X, Expected, 1e-3);
		TestEqual(TEXT("the height is not lagged when the ship stays level"), Chase.LocationCm.Z, 250.0, 1e-3);
	});

	It("settles further behind at a steady speed, by the lag's own distance", [this]()
	{
		// 60 m/s at 60 Hz: the steady lag is v Dt e^(-k Dt) / (1 - e^(-k Dt)) = 5.51 m, 19.51 m behind in all (the
		// prototype reads 19.5 m at 60 u/s).
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 60.f;
		FVector Ship = FVector::ZeroVector;
		for (int32 Step = 0; Step < 180; ++Step)
		{
			Ship.X += 6000.0 * Dt;
			Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, false, C);
		}
		const double Keep = FMath::Exp(-10.0 * Dt);
		const double Behind = 1400.0 + 6000.0 * Dt * Keep / (1.0 - Keep);
		TestEqual(TEXT("distance behind at 60 m/s"), Ship.X - Chase.LocationCm.X, Behind, 0.5);
	});

	It("snaps onto the boom point on bSnap, after Reset and with no lag speed", [this]()
	{
		const float Dt = 1.f / 60.f;
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		Chase.Update(FVector(5000.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, 0.0, Dt, true, C);
		TestEqual(TEXT("bSnap"), Chase.LocationCm.X, 5000.0 - 1400.0, 1e-3);

		Chase.Reset();
		TestFalse(TEXT("Reset: not started"), Chase.bStarted);
		Chase.Update(FVector(9000.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		TestEqual(TEXT("after Reset"), Chase.LocationCm.X, 9000.0 - 1400.0, 1e-3);

		C.CameraLagSpeed = 0.f;
		Chase.Update(FVector(20000.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
		TestEqual(TEXT("CameraLagSpeed 0 is no lag"), Chase.LocationCm.X, 20000.0 - 1400.0, 1e-3);
	});

	It("does not move without a step", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 1.f / 60.f, false, C);
		Chase.Update(FVector(5000.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, TopAfterburnerMs, 0.f, false, C);
		TestEqual(TEXT("location held"), Chase.LocationCm.X, -1400.0, 1e-6);
		TestEqual(TEXT("tilt held"), Chase.TiltDeg, 0.f, 1e-6f);
	});

	It("looks at the ship with the horizon level, lifted by the tilt", [this]()
	{
		FFlightChaseCamera Chase;
		const FVector Ship(0.0, 0.0, 1000.0);
		const FQuat Rest = Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, 1.f / 60.f, false, C);
		const FVector ToShip = Ship - Chase.LocationCm;
		TestEqual(TEXT("at rest the ship is dead centre"), AngleDeg(Rest.GetForwardVector(), ToShip), 0.0, 1e-4);
		TestEqual(TEXT("the horizon is level"), Rest.GetRightVector().Z, 0.0, 1e-6);

		// At the afterburner's top speed a snap puts the tilt on its 2 deg target: the view looks 2 deg above the ship.
		const FQuat Fast = Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, TopAfterburnerMs, 1.f / 60.f, true, C);
		TestEqual(TEXT("snapped tilt"), Chase.TiltDeg, 2.f, 1e-5f);
		TestEqual(TEXT("the ship sits 2 deg off the view axis"), AngleDeg(Fast.GetForwardVector(), ToShip), 2.0, 1e-3);
		TestTrue(TEXT("... below it: the view points above the ship"), Fast.GetForwardVector().Z > ToShip.GetSafeNormal().Z);
		TestEqual(TEXT("still level"), Fast.GetRightVector().Z, 0.0, 1e-6);
	});

	It("eases the tilt to CameraSpeedTiltDeg x the speed's share by 1 - e^(-CameraTiltInterpSpeed x Dt), at most 30 deg", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 0.1f, false, C);
		TestEqual(TEXT("at rest"), Chase.TiltDeg, 0.f, 1e-6f);
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, TopAfterburnerMs / 2.0, 0.1f, false, C);
		TestEqual(TEXT("half speed, one 0.1 s step"), Chase.TiltDeg, 1.f * (1.f - FMath::Exp(-0.6f)), 1e-5f);

		C.CameraTiltInterpSpeed = 0.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 400.0, 0.1f, false, C);
		TestEqual(TEXT("past the top speed the share stays 1; InterpSpeed 0 is at once"), Chase.TiltDeg, 2.f, 1e-6f);
		C.CameraSpeedTiltDeg = 50.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 400.0, 0.1f, false, C);
		TestEqual(TEXT("clamped to 30"), Chase.TiltDeg, 30.f, 1e-6f);
	});

	It("measures the speed's share of the afterburner's top speed", [this]()
	{
		// The multiplier is the float 1.8f (1.79999995), so the top speed is 216 to about 1e-5 m/s, not exactly.
		TestEqual(TEXT("rest"), FFlightChaseCamera::SpeedRatio(0.0, C), 0.0, 1e-9);
		TestEqual(TEXT("half"), FFlightChaseCamera::SpeedRatio(108.0, C), 0.5, 1e-6);
		TestEqual(TEXT("top"), FFlightChaseCamera::SpeedRatio(216.0, C), 1.0, 1e-6);
		TestEqual(TEXT("past the top"), FFlightChaseCamera::SpeedRatio(500.0, C), 1.0, 1e-9);
		TestEqual(TEXT("a negative speed is rest"), FFlightChaseCamera::SpeedRatio(-10.0, C), 0.0, 1e-9);
		C.TopSpeed = 0.f;
		TestEqual(TEXT("no top speed, no share"), FFlightChaseCamera::SpeedRatio(50.0, C), 0.0, 1e-9);
	});

	It("widens the FOV by AfterburnerFOVBonus x the speed's share, an override first, within 10-170", [this]()
	{
		TestEqual(TEXT("rest"), FFlightChaseCamera::TargetFOV(0.0, C, {}), 90.f, 1e-5f);
		TestEqual(TEXT("half"), FFlightChaseCamera::TargetFOV(108.0, C, {}), 97.f, 1e-4f);
		TestEqual(TEXT("top"), FFlightChaseCamera::TargetFOV(216.0, C, {}), 104.f, 1e-4f);
		TestEqual(TEXT("the override wins"), FFlightChaseCamera::TargetFOV(216.0, C, TOptional<float>(75.f)), 75.f, 1e-5f);
		TestEqual(TEXT("clamped to 170"), FFlightChaseCamera::TargetFOV(0.0, C, TOptional<float>(200.f)), 170.f, 1e-5f);

		TestEqual(TEXT("one 0.1 s step from 90 toward 104"), FFlightChaseCamera::UpdateFOV(90.f, 216.0, 0.1f, C, {}),
			90.f + 14.f * (1.f - FMath::Exp(-0.4f)), 1e-4f);
		TestEqual(TEXT("no step, no change"), FFlightChaseCamera::UpdateFOV(95.f, 216.0, 0.f, C, {}), 95.f, 1e-6f);
		C.FOVInterpSpeed = 0.f;
		TestEqual(TEXT("FOVInterpSpeed 0 is at once"), FFlightChaseCamera::UpdateFOV(90.f, 216.0, 0.1f, C, {}), 104.f, 1e-4f);
	});

	Describe("position inertia", [this]()
	{
		BeforeEach([this]()
		{
			C.CameraPositionDamping = 0.6f; // with CameraLagSpeed 10: 12 rad/s, damped to 9.6 rad/s
		});

		It("settles speed / CameraLagSpeed behind a steady ship at any frame rate", [this]()
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 120.f })
			{
				FFlightChaseCamera Chase;
				FVector Ship = FVector::ZeroVector;
				const int32 Steps = FMath::RoundToInt(3.f / Dt);
				for (int32 Step = 0; Step < Steps; ++Step)
				{
					Ship.X += 6000.0 * Dt;
					Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, false, C);
				}
				TestEqual(*FString::Printf(TEXT("14 m + 60 m/s / 10 at %.0f Hz"), 1.f / Dt), Ship.X - Chase.LocationCm.X, 2000.0, 0.01);
			}
		});

		It("starts from rest with inertia, where the plain lag moves at once", [this]()
		{
			const float Dt = 1.f / 60.f;
			FFlightChaseCamera Chase;
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
			Chase.Update(FVector(100.0, 0.0, 0.0), FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
			// The plain lag covers 1 - e^(-10 / 60) = 15.4 cm of this 1 m move in the same step.
			const double Moved = Chase.LocationCm.X + 1400.0;
			TestTrue(*FString::Printf(TEXT("moved %.3f cm"), Moved), Moved > 0.0 && Moved < 5.0);
		});

		It("overshoots the rest distance when the ship stops dead, then comes back to it", [this]()
		{
			const float Dt = 1.f / 120.f;
			FFlightChaseCamera Chase;
			FVector Ship = FVector::ZeroVector;
			for (int32 Step = 0; Step < 360; ++Step)
			{
				Ship.X += 6000.0 * Dt;
				Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, false, C);
			}
			double Closest = TNumericLimits<double>::Max();
			for (int32 Step = 0; Step < 360; ++Step)
			{
				Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
				Closest = FMath::Min(Closest, Ship.X - Chase.LocationCm.X);
			}
			// e^(-7.2 t) (-600 cos 9.6 t + 175 sin 9.6 t) peaks at t = 0.231 s, 95 cm past the rest distance.
			TestEqual(TEXT("closest"), Closest, 1400.0 - 95.0, 1.0);
			TestEqual(TEXT("back at the rest distance"), Ship.X - Chase.LocationCm.X, 1400.0, 0.1);
		});

		It("follows with the plain lag while its inertia is blocked: no overshoot when the ship stops dead", [this]()
		{
			const float Dt = 1.f / 120.f;
			FFlightChaseCamera Chase;
			Chase.bInertiaBlocked = true;
			FVector Ship = FVector::ZeroVector;
			for (int32 Step = 0; Step < 360; ++Step)
			{
				Ship.X += 6000.0 * Dt;
				Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, false, C);
			}
			double Closest = TNumericLimits<double>::Max();
			for (int32 Step = 0; Step < 360; ++Step)
			{
				Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
				Closest = FMath::Min(Closest, Ship.X - Chase.LocationCm.X);
			}
			// The spring comes 95 cm past the rest distance (above); the plain lag only closes in on it.
			TestTrue(*FString::Printf(TEXT("never past the rest distance: closest %.4f cm"), Closest), Closest > 1400.0 - 1e-3);
			TestEqual(TEXT("back at the rest distance"), Ship.X - Chase.LocationCm.X, 1400.0, 0.1);
		});

		It("stops dead on a snap, with no velocity left over", [this]()
		{
			const float Dt = 1.f / 60.f;
			FFlightChaseCamera Chase;
			FVector Ship = FVector::ZeroVector;
			for (int32 Step = 0; Step < 60; ++Step)
			{
				Ship.X += 6000.0 * Dt;
				Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, false, C);
			}
			Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, true, C);
			Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 0.0, Dt, false, C);
			TestEqual(TEXT("still on the boom point"), Ship.X - Chase.LocationCm.X, 1400.0, 1e-6);
		});
	});

	Describe("view lag", [this]()
	{
		/** Runs Seconds of a steady yaw at RateDeg, from YawDeg; returns the view's signed offset from the ship at each step, deg (+ = the ship is on the view's right). */
		const auto TurnFor = [this](FFlightChaseCamera& Chase, double& YawDeg, double RateDeg, double Seconds, float Dt)
		{
			TArray<double> Offsets;
			const int32 Steps = FMath::RoundToInt(Seconds / Dt);
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				YawDeg += RateDeg * Dt;
				const FQuat View = Chase.Update(FVector::ZeroVector, FRotator(0.0, YawDeg, 0.0).Vector(), FQuat::Identity, 0.0, Dt, false, C);
				const FVector ToShip = (FVector::ZeroVector - Chase.LocationCm).GetSafeNormal();
				Offsets.Add(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToShip | View.GetRightVector(), -1.0, 1.0))));
			}
			return Offsets;
		};

		BeforeEach([this]()
		{
			// No position lag and a level boom: the view turns exactly as fast as the nose.
			C.CameraLagSpeed = 0.f;
			C.CameraHeight = 0.f;
			C.CameraLookLagSpeed = 10.f;
			C.CameraLookDamping = 0.6f;
			C.CameraLookMaxOffsetDeg = 30.f;
		});

		It("trails a steady turn by the turn rate / CameraLookLagSpeed, the ship leading into the turn", [this, TurnFor]()
		{
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			const TArray<double> Offsets = TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f);
			// 60 deg/s is 1.047 rad/s: atan(1.047 / 10) = 5.98 deg.
			TestEqual(TEXT("the ship right of the centre in a right turn"), Offsets.Last(), 5.98, 0.1);
		});

		It("with bCameraLookLeads runs ahead of a turn by as much, the ship swinging to the outside, and comes back", [this, TurnFor]()
		{
			C.bCameraLookLeads = true;
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			const TArray<double> During = TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f);
			TestEqual(TEXT("the ship left of the centre in a right turn"), During.Last(), -5.98, 0.1);
			const TArray<double> After = TurnFor(Chase, Yaw, 0.0, 2.0, 1.f / 120.f);
			TestTrue(*FString::Printf(TEXT("it swings past the centre the other way: %.3f deg"), FMath::Max(After)), FMath::Max(After) > 0.1);
			TestEqual(TEXT("dead centre in the end"), After.Last(), 0.0, 1e-3);
		});

		It("with bCameraLookLeads still stops at CameraLookMaxOffsetDeg", [this, TurnFor]()
		{
			C.bCameraLookLeads = true;
			C.CameraLookMaxOffsetDeg = 8.f;
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			TestEqual(TEXT("at the limit, outside the turn"), TurnFor(Chase, Yaw, 360.0, 2.0, 1.f / 60.f).Last(), -8.0, 1e-3);
		});

		It("never trails further than CameraLookMaxOffsetDeg", [this, TurnFor]()
		{
			C.CameraLookMaxOffsetDeg = 8.f;
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			const TArray<double> Offsets = TurnFor(Chase, Yaw, 360.0, 2.0, 1.f / 60.f);
			double Largest = 0.0;
			for (const double Offset : Offsets)
			{
				Largest = FMath::Max(Largest, FMath::Abs(Offset));
			}
			TestEqual(TEXT("up against the limit"), Largest, 8.0, 1e-3);
			TestEqual(TEXT("still there at the end"), Offsets.Last(), 8.0, 1e-3);
		});

		It("overshoots when the turn ends, then settles with the ship on the centre", [this, TurnFor]()
		{
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f);
			const TArray<double> After = TurnFor(Chase, Yaw, 0.0, 2.0, 1.f / 120.f);
			TestTrue(*FString::Printf(TEXT("the view swings past the ship: %.3f deg"), FMath::Min(After)), FMath::Min(After) < -0.1);
			TestEqual(TEXT("dead centre in the end"), After.Last(), 0.0, 1e-3);
		});

		It("does not overshoot at CameraLookDamping 0", [this, TurnFor]()
		{
			C.CameraLookDamping = 0.f;
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			const TArray<double> During = TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f);
			TestTrue(*FString::Printf(TEXT("it still trails: %.3f deg"), During.Last()), During.Last() > 5.0);
			const TArray<double> After = TurnFor(Chase, Yaw, 0.0, 2.0, 1.f / 120.f);
			TestTrue(*FString::Printf(TEXT("never past the ship: %.5f deg"), FMath::Min(After)), FMath::Min(After) > -1e-3);
		});

		It("gives the same trail at any frame rate", [this, TurnFor]()
		{
			FFlightChaseCamera Fast;
			FFlightChaseCamera Slow;
			double FastYaw = 0.0;
			double SlowYaw = 0.0;
			const double FastOffset = TurnFor(Fast, FastYaw, 60.0, 2.0, 1.f / 240.f).Last();
			const double SlowOffset = TurnFor(Slow, SlowYaw, 60.0, 2.0, 1.f / 30.f).Last();
			TestEqual(TEXT("the trail itself"), FastOffset, 5.98, 0.1);
			TestEqual(TEXT("30 Hz against 240 Hz"), SlowOffset, FastOffset, 0.05);
		});

		It("keeps the horizon level while it trails", [this]()
		{
			FFlightChaseCamera Chase;
			FQuat View = FQuat::Identity;
			double Yaw = 0.0;
			for (int32 Step = 0; Step < 120; ++Step)
			{
				Yaw += 1.0;
				View = Chase.Update(FVector::ZeroVector, FRotator(0.0, Yaw, 0.0).Vector(), FQuat::Identity, 0.0, 1.f / 120.f, false, C);
			}
			TestEqual(TEXT("no roll"), View.GetRightVector().Z, 0.0, 1e-6);
			TestFalse(TEXT("no NaN"), View.ContainsNaN());
		});

		It("snaps onto the ship and holds on a step without time", [this, TurnFor]()
		{
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			TurnFor(Chase, Yaw, 60.0, 1.0, 1.f / 120.f);
			const FVector Before = Chase.LookDirection;
			TestEqual(TEXT("it was trailing"), AngleDeg(Before, -Chase.LocationCm), 5.98, 0.2);
			Chase.Update(FVector::ZeroVector, FRotator(0.0, Yaw, 0.0).Vector(), FQuat::Identity, 0.0, 0.f, false, C);
			TestTrue(TEXT("no time, no move"), Chase.LookDirection.Equals(Before, 1e-9));

			const FQuat View = Chase.Update(FVector::ZeroVector, FRotator(0.0, Yaw, 0.0).Vector(), FQuat::Identity, 0.0, 1.f / 120.f, true, C);
			TestEqual(TEXT("the snap looks straight at the ship"), AngleDeg(View.GetForwardVector(), -Chase.LocationCm), 0.0, 1e-4);
			TestTrue(TEXT("no velocity left over"), Chase.LookVelocity.IsNearlyZero(1e-9));
		});

		It("stays on the ship with no limit", [this, TurnFor]()
		{
			C.CameraLookMaxOffsetDeg = 0.f;
			FFlightChaseCamera Chase;
			double Yaw = 0.0;
			TestEqual(TEXT("no trail"), TurnFor(Chase, Yaw, 60.0, 1.0, 1.f / 120.f).Last(), 0.0, 1e-4);
		});

		Describe("with its inertia blocked", [this, TurnFor]()
		{
			BeforeEach([this]()
			{
				// The game ship's look: ahead of the turn, at most 8 deg off.
				C.bCameraLookLeads = true;
				C.CameraLookMaxOffsetDeg = 8.f;
			});

			It("keeps the ship on the centre through a turn, from its first update", [this, TurnFor]()
			{
				FFlightChaseCamera Chase;
				Chase.bInertiaBlocked = true;
				double Yaw = 0.0;
				double Largest = 0.0;
				for (const double Offset : TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f))
				{
					Largest = FMath::Max(Largest, FMath::Abs(Offset));
				}
				TestTrue(*FString::Printf(TEXT("at most %.5f deg off the ship"), Largest), Largest < 1e-3);
			});

			It("eases the view back to the ship when blocked in a turn, the limit shrinking by e^(-CameraLookLagSpeed x t)", [this, TurnFor]()
			{
				FFlightChaseCamera Chase;
				double Yaw = 0.0;
				TestEqual(TEXT("ahead of the turn first"), TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f).Last(), -5.98, 0.1);
				Chase.bInertiaBlocked = true;
				const TArray<double> After = TurnFor(Chase, Yaw, 60.0, 1.0, 1.f / 120.f);
				// 8 deg x e^(-10 t) stays above the 5.98 deg offset for the first 0.029 s, so the first step does not jump.
				TestEqual(TEXT("no jump on the first step"), After[0], -5.98, 0.1);
				const double Limit = 8.0 * FMath::Exp(-2.5);
				TestTrue(*FString::Printf(TEXT("0.25 s in: %.4f deg, within %.4f"), After[29], Limit), FMath::Abs(After[29]) <= Limit + 1e-6);
				TestTrue(*FString::Printf(TEXT("centred after 1 s: %.5f deg"), After.Last()), FMath::Abs(After.Last()) < 1e-3);
			});

			It("runs ahead of the turn again once unblocked, easing out from the centre", [this, TurnFor]()
			{
				FFlightChaseCamera Chase;
				Chase.bInertiaBlocked = true;
				double Yaw = 0.0;
				TestEqual(TEXT("centred while blocked"), TurnFor(Chase, Yaw, 60.0, 1.0, 1.f / 120.f).Last(), 0.0, 1e-3);
				Chase.bInertiaBlocked = false;
				const TArray<double> After = TurnFor(Chase, Yaw, 60.0, 2.0, 1.f / 120.f);
				const double FirstLimit = 8.0 * (1.0 - FMath::Exp(-10.0 / 120.0));
				TestTrue(*FString::Printf(TEXT("no jump on the first step: %.4f deg, within %.4f"), After[0], FirstLimit), FMath::Abs(After[0]) <= FirstLimit + 1e-6);
				TestEqual(TEXT("ahead of the turn again"), After.Last(), -5.98, 0.1);
			});
		});
	});

	Describe("shake", [this]()
	{
		BeforeEach([this]()
		{
			// The prototype's numbers: 60 m/s top speed, 100 m/s with the afterburner, shake 0.03 m, buzz 0.05 m.
			C.TopSpeed = 60.f;
			C.AfterburnerMultiplier = 100.f / 60.f;
			C.CameraShakeAmplitude = 0.03f;
			C.CameraBurnShakeAmplitude = 0.05f;
		});

		// The expected numbers below are hand-derived at t = 1 s, in cm: sin(7.1) = 0.728969, sin(11.3) = -0.954019,
		// sin(31) = -0.404038, sin(47) = 0.123573.
		It("shakes nothing with the plugin's default amplitudes", [this]()
		{
			const FFlightControlParams Defaults;
			TestTrue(TEXT("no shake at any speed"), FFlightChaseCamera::ShakeOffsetCm(1.0, 500.0, Defaults).IsZero());
		});

		It("shakes nothing at rest", [this]()
		{
			TestTrue(TEXT("no shake at 0 m/s"), FFlightChaseCamera::ShakeOffsetCm(1.0, 0.0, C).IsZero());
		});

		It("shakes along the view's right and up by the slow sines below TopSpeed", [this]()
		{
			const FVector Half = FFlightChaseCamera::ShakeOffsetCm(1.0, 50.0, C);
			TestEqual(TEXT("never along the view"), Half.X, 0.0, 1e-9);
			TestEqual(TEXT("right: 3 cm x 0.5 x sin(7.1)"), Half.Y, 1.093454, 1e-4);
			TestEqual(TEXT("up: 3 cm x 0.5 x sin(11.3)"), Half.Z, -1.431029, 1e-4);
		});

		It("adds the fast sines from TopSpeed to the afterburner's top speed", [this]()
		{
			const FVector Burn = FFlightChaseCamera::ShakeOffsetCm(1.0, 80.0, C);
			TestEqual(TEXT("right: 3 x 0.8 x sin(7.1) + 5 x 0.5 x sin(31)"), Burn.Y, 0.739432, 1e-4);
			TestEqual(TEXT("up: 3 x 0.8 x sin(11.3) + 5 x 0.5 x sin(47)"), Burn.Z, -1.980713, 1e-4);
			const FVector Top = FFlightChaseCamera::ShakeOffsetCm(1.0, 100.0, C);
			TestEqual(TEXT("right at the top"), Top.Y, 0.166719, 1e-4);
			TestEqual(TEXT("up at the top"), Top.Z, -2.244192, 1e-4);
			TestTrue(TEXT("a drift boost past the top shakes no harder"),
				FFlightChaseCamera::ShakeOffsetCm(1.0, 120.0, C).Equals(Top, 1e-6));
		});

		It("measures the burn from TopSpeed to the afterburner's top speed", [this]()
		{
			TestEqual(TEXT("below TopSpeed"), FFlightChaseCamera::BurnRatio(30.0, C), 0.0, 1e-9);
			TestEqual(TEXT("at TopSpeed"), FFlightChaseCamera::BurnRatio(60.0, C), 0.0, 1e-6);
			TestEqual(TEXT("halfway"), FFlightChaseCamera::BurnRatio(80.0, C), 0.5, 1e-6);
			TestEqual(TEXT("at the top"), FFlightChaseCamera::BurnRatio(100.0, C), 1.0, 1e-6);
			TestEqual(TEXT("past the top"), FFlightChaseCamera::BurnRatio(300.0, C), 1.0, 1e-9);
			C.AfterburnerMultiplier = 1.f;
			TestEqual(TEXT("an afterburner that adds nothing has no burn"), FFlightChaseCamera::BurnRatio(300.0, C), 0.0, 1e-9);
		});

		It("runs its clock with the updates and holds it on a step without time", [this]()
		{
			FFlightChaseCamera Chase;
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 0.25f, false, C);
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 0.25f, false, C);
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 0.f, false, C);
			TestEqual(TEXT("0.25 + 0.25 + 0"), Chase.ShakeSeconds, 0.5, 1e-9);
		});
	});

	It("keeps a valid look when the camera is straight above the ship", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.bStarted = true;
		Chase.LocationCm = FVector(0.0, 0.0, 1000.0);
		const FQuat Look = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 0.0, 0.f, false, C);
		TestTrue(TEXT("a unit rotation"), Look.IsNormalized());
		TestTrue(TEXT("no NaN"), !Look.ContainsNaN());
		TestEqual(TEXT("looking straight down at the ship"), AngleDeg(Look.GetForwardVector(), -FVector::UpVector), 0.0, 1e-3);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
