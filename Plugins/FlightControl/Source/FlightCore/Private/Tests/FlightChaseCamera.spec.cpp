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
		Chase.Update(Ship, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 1.f / 60.f, false, C);
		TestTrue(*FString::Printf(TEXT("14 m back, 2.5 m up: %s"), *(Chase.LocationCm - Ship).ToString()),
			(Chase.LocationCm - Ship).Equals(FVector(-1400.0, 0.0, 250.0), 1e-3));
		TestTrue(TEXT("started"), Chase.bStarted);
	});

	It("pitches the boom with the nose and keeps the height on the boom's own up axis", [this]()
	{
		// Nose 30 deg up: back 14 m along it, up 2.5 m along its up axis.
		const FVector Nose = FRotator(30.0, 0.0, 0.0).Vector();
		const FRotator Boom = FFlightChaseCamera::BoomRotation(Nose, FVector2D::ZeroVector);
		TestEqual(TEXT("boom pitch"), Boom.Pitch, 30.0, 1e-6);
		TestEqual(TEXT("boom roll"), Boom.Roll, 0.0, 1e-9);
		const FVector Offset = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, Boom, C);
		const double S = FMath::Sin(FMath::DegreesToRadians(30.0));
		const double Co = FMath::Cos(FMath::DegreesToRadians(30.0));
		const FVector Expected = -FVector(Co, 0.0, S) * 1400.0 + FVector(-S, 0.0, Co) * 250.0;
		TestTrue(*FString::Printf(TEXT("pitched boom point %s, expected %s"), *Offset.ToString(), *Expected.ToString()),
			Offset.Equals(Expected, 1e-3));
	});

	It("turns the boom with the free look the way the spring arm turns (yaw + X, pitch + Y), the pitch within 89 deg", [this]()
	{
		const FRotator Right = FFlightChaseCamera::BoomRotation(FVector::ForwardVector, FVector2D(90.0, 0.0));
		TestEqual(TEXT("free look yaw"), Right.Yaw, 90.0, 1e-6);
		const FVector Offset = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, Right, C);
		TestTrue(*FString::Printf(TEXT("looking right puts the camera on the left: %s"), *Offset.ToString()),
			Offset.Equals(FVector(0.0, -1400.0, 250.0), 1e-3));
		const FRotator Up = FFlightChaseCamera::BoomRotation(FRotator(30.0, 0.0, 0.0).Vector(), FVector2D(0.0, 80.0));
		TestEqual(TEXT("30 + 80 deg stops at 89"), Up.Pitch, 89.0, 1e-6);
		const FRotator Down = FFlightChaseCamera::BoomRotation(FRotator(-30.0, 0.0, 0.0).Vector(), FVector2D(0.0, -80.0));
		TestEqual(TEXT("-30 - 80 deg stops at -89"), Down.Pitch, -89.0, 1e-6);
	});

	It("follows a moving boom point by 1 - e^(-CameraLagSpeed x Dt) per step", [this]()
	{
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 60.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, false, C);
		Chase.Update(FVector(100.0, 0.0, 0.0), FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, false, C);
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
			Chase.Update(Ship, FVector::ForwardVector, FVector2D::ZeroVector, 60.0, Dt, false, C);
		}
		const double Keep = FMath::Exp(-10.0 * Dt);
		const double Behind = 1400.0 + 6000.0 * Dt * Keep / (1.0 - Keep);
		TestEqual(TEXT("distance behind at 60 m/s"), Ship.X - Chase.LocationCm.X, Behind, 0.5);
	});

	It("snaps onto the boom point on bSnap, after Reset and with no lag speed", [this]()
	{
		const float Dt = 1.f / 60.f;
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, false, C);
		Chase.Update(FVector(5000.0, 0.0, 0.0), FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, true, C);
		TestEqual(TEXT("bSnap"), Chase.LocationCm.X, 5000.0 - 1400.0, 1e-3);

		Chase.Reset();
		TestFalse(TEXT("Reset: not started"), Chase.bStarted);
		Chase.Update(FVector(9000.0, 0.0, 0.0), FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, false, C);
		TestEqual(TEXT("after Reset"), Chase.LocationCm.X, 9000.0 - 1400.0, 1e-3);

		C.CameraLagSpeed = 0.f;
		Chase.Update(FVector(20000.0, 0.0, 0.0), FVector::ForwardVector, FVector2D::ZeroVector, 0.0, Dt, false, C);
		TestEqual(TEXT("CameraLagSpeed 0 is no lag"), Chase.LocationCm.X, 20000.0 - 1400.0, 1e-3);
	});

	It("does not move without a step", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 1.f / 60.f, false, C);
		Chase.Update(FVector(5000.0, 0.0, 0.0), FVector::ForwardVector, FVector2D::ZeroVector, TopAfterburnerMs, 0.f, false, C);
		TestEqual(TEXT("location held"), Chase.LocationCm.X, -1400.0, 1e-6);
		TestEqual(TEXT("tilt held"), Chase.TiltDeg, 0.f, 1e-6f);
	});

	It("looks at the ship with the horizon level, lifted by the tilt", [this]()
	{
		FFlightChaseCamera Chase;
		const FVector Ship(0.0, 0.0, 1000.0);
		const FQuat Rest = Chase.Update(Ship, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 1.f / 60.f, false, C);
		const FVector ToShip = Ship - Chase.LocationCm;
		TestEqual(TEXT("at rest the ship is dead centre"), AngleDeg(Rest.GetForwardVector(), ToShip), 0.0, 1e-4);
		TestEqual(TEXT("the horizon is level"), Rest.GetRightVector().Z, 0.0, 1e-6);

		// At the afterburner's top speed a snap puts the tilt on its 2 deg target: the view looks 2 deg above the ship.
		const FQuat Fast = Chase.Update(Ship, FVector::ForwardVector, FVector2D::ZeroVector, TopAfterburnerMs, 1.f / 60.f, true, C);
		TestEqual(TEXT("snapped tilt"), Chase.TiltDeg, 2.f, 1e-5f);
		TestEqual(TEXT("the ship sits 2 deg off the view axis"), AngleDeg(Fast.GetForwardVector(), ToShip), 2.0, 1e-3);
		TestTrue(TEXT("... below it: the view points above the ship"), Fast.GetForwardVector().Z > ToShip.GetSafeNormal().Z);
		TestEqual(TEXT("still level"), Fast.GetRightVector().Z, 0.0, 1e-6);
	});

	It("eases the tilt to CameraSpeedTiltDeg x the speed's share by 1 - e^(-CameraTiltInterpSpeed x Dt), at most 30 deg", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 0.1f, false, C);
		TestEqual(TEXT("at rest"), Chase.TiltDeg, 0.f, 1e-6f);
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, TopAfterburnerMs / 2.0, 0.1f, false, C);
		TestEqual(TEXT("half speed, one 0.1 s step"), Chase.TiltDeg, 1.f * (1.f - FMath::Exp(-0.6f)), 1e-5f);

		C.CameraTiltInterpSpeed = 0.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 400.0, 0.1f, false, C);
		TestEqual(TEXT("past the top speed the share stays 1; InterpSpeed 0 is at once"), Chase.TiltDeg, 2.f, 1e-6f);
		C.CameraSpeedTiltDeg = 50.f;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 400.0, 0.1f, false, C);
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
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 0.25f, false, C);
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 0.25f, false, C);
			Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 0.f, false, C);
			TestEqual(TEXT("0.25 + 0.25 + 0"), Chase.ShakeSeconds, 0.5, 1e-9);
		});
	});

	It("keeps a valid look when the camera is straight above the ship", [this]()
	{
		FFlightChaseCamera Chase;
		Chase.bStarted = true;
		Chase.LocationCm = FVector(0.0, 0.0, 1000.0);
		const FQuat Look = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FVector2D::ZeroVector, 0.0, 0.f, false, C);
		TestTrue(TEXT("a unit rotation"), Look.IsNormalized());
		TestTrue(TEXT("no NaN"), !Look.ContainsNaN());
		TestEqual(TEXT("looking straight down at the ship"), AngleDeg(Look.GetForwardVector(), -FVector::UpVector), 0.0, 1e-3);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
