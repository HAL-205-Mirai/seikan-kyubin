#include "Misc/AutomationTest.h"
#include "FlightCoreLimits.h"
#include "FlightLookMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightLookMathSpec, "FlightControl.Core.FlightLookMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;

	void ExpectNear(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	/** One free look step from Look. */
	FFlightFreeLook Step(FFlightFreeLook Look, const FVector2D& Mouse, const FVector2D& Stick, bool bLooking, float Dt)
	{
		FlightLookMath::UpdateFreeLook(Look, Mouse, Stick, bLooking, Dt, C);
		return Look;
	}

	/** A free look held still at the turntable angles: yaw X, pitch Y. */
	static FFlightFreeLook At(double X, double Y)
	{
		FFlightFreeLook Look;
		Look.Offset = FVector2D(X, Y);
		Look.Rotation = FRotator(Y, X, 0.0).Quaternion();
		return Look;
	}

	/** Where the view looks and its right and up, the boom looking along +X with its right +Y and its up +Z. */
	static FVector Forward(const FFlightFreeLook& Look) { return Look.Rotation.RotateVector(FVector::ForwardVector); }
	static FVector Right(const FFlightFreeLook& Look) { return Look.Rotation.RotateVector(FVector::RightVector); }
	static FVector Up(const FFlightFreeLook& Look) { return Look.Rotation.RotateVector(FVector::UpVector); }

	/** The angle between two directions, deg. */
	static double AngleDeg(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal() | B.GetSafeNormal(), -1.0, 1.0)));
	}

	/** How far a free look state is turned from centre, deg. */
	static double TurnedDeg(const FFlightFreeLook& Look)
	{
		return FMath::RadiansToDegrees(Look.Rotation.AngularDistance(FQuat::Identity));
	}

	/** The view's angular velocity from one state to the next, deg/s, in the boom's heading frame. */
	static FVector TurnRateDegS(const FFlightFreeLook& From, const FFlightFreeLook& To, float Dt)
	{
		FQuat Delta = To.Rotation * From.Rotation.Inverse();
		if (Delta.W < 0.0)
		{
			Delta = FQuat(-Delta.X, -Delta.Y, -Delta.Z, -Delta.W);
		}
		const FVector Vector(Delta.X, Delta.Y, Delta.Z);
		const double HalfSine = Vector.Size();
		return HalfSine > 0.0 ? Vector * (FMath::RadiansToDegrees(2.0 * FMath::Atan2(HalfSine, Delta.W)) / HalfSine / Dt) : FVector::ZeroVector;
	}

END_DEFINE_SPEC(FFlightLookMathSpec)

void FFlightLookMathSpec::Define()
{
	BeforeEach([this]() { C = FFlightControlParams(); });

	Describe("Camera", [this]()
	{
		It("engages stick look past the threshold", [this]()
		{
			TestFalse(TEXT("noise"), FlightLookMath::IsStickLooking(FVector2D(0.03, 0.03), C));
			TestTrue(TEXT("push"), FlightLookMath::IsStickLooking(FVector2D(0.1, 0.0), C));
		});
		It("turns the view with mouse and stick, up is +Y, within the limits", [this]()
		{
			ExpectNear(TEXT("mouse"), Step(At(0.0, 0.0), FVector2D(10.0, 5.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(66.0, 33.0));
			ExpectNear(TEXT("stick one second"), Step(At(0.0, 0.0), FVector2D::ZeroVector, FVector2D(0.5, -0.25), true, 1.f).Offset, FVector2D(70.0, -35.0));
			ExpectNear(TEXT("limits"), Step(At(160.0, 75.0), FVector2D(100.0, 100.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(170.0, 80.0));
			const FFlightFreeLook Turned = Step(At(0.0, 0.0), FVector2D(10.0, 5.0), FVector2D::ZeroVector, true, 0.016f);
			TestTrue(TEXT("the rotation is the two angles, yaw then pitch"), Turned.Rotation.Equals(FRotator(33.0, 66.0, 0.0).Quaternion(), 1e-6));
			C.bInvertFreeLookPitch = true;
			ExpectNear(TEXT("inverted"), Step(At(0.0, 0.0), FVector2D(0.0, 5.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(0.0, -33.0));
		});
		It("runs one axis all the way round at a limit of 180 and stops the other at its limit", [this]()
		{
			C.FreeLookYawLimit = 180.f;
			// 170 + 10 mouse units at 6.6 deg is 236: once round past 180 it reads -124.
			ExpectNear(TEXT("yaw past 180"), Step(At(170.0, 0.0), FVector2D(10.0, 0.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(-124.0, 0.0));
			// Full stick for 3 s: the yaw turns 420 deg, one turn and 60 more; the pitch stops at 80.
			ExpectNear(TEXT("stick three seconds"), Step(At(0.0, 0.0), FVector2D::ZeroVector, FVector2D(1.0, -1.0), true, 3.f).Offset, FVector2D(60.0, -80.0));
			C.FreeLookYawLimit = 179.f;
			ExpectNear(TEXT("179 is a wall"), Step(At(170.0, 0.0), FVector2D(10.0, 0.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(179.0, 0.0));
			// A pitch limit between 90 and 180 lets the view over the top and stops it there.
			C.FreeLookPitchLimit = 120.f;
			ExpectNear(TEXT("a pitch limit of 120 is a wall past the top"),
				Step(At(0.0, 110.0), FVector2D(0.0, 10.0), FVector2D::ZeroVector, true, 0.016f).Offset, FVector2D(0.0, 120.0));
		});
		It("orbits freely with both limits at 180: right moves the view right, over the top too", [this]()
		{
			C.FreeLookYawLimit = 180.f;
			C.FreeLookPitchLimit = 180.f;
			TestTrue(TEXT("both limits at 180 is the free orbit"), FlightLookMath::IsFreeOrbit(C));
			const FFlightFreeLook Right140 = Step(FFlightFreeLook(), FVector2D::ZeroVector, FVector2D(1.0, 0.0), true, 1.f);
			TestTrue(TEXT("from centre a right turn is a plain yaw"), Right140.Rotation.Equals(FRotator(0.0, 140.0, 0.0).Quaternion(), 1e-6));
			ExpectNear(TEXT("and reads as one"), Right140.Offset, FVector2D(140.0, 0.0));
			// Up for 180 deg takes the view over the top, upside down; then the mouse goes right by one unit (6.6 deg).
			const FFlightFreeLook Over = Step(FFlightFreeLook(), FVector2D::ZeroVector, FVector2D(0.0, 1.0), true, 180.f / 140.f);
			TestTrue(*FString::Printf(TEXT("over the top, upside down: up %s"), *Up(Over).ToString()), Up(Over).Z < -0.99);
			const FFlightFreeLook Then = Step(Over, FVector2D(1.0, 0.0), FVector2D::ZeroVector, true, 0.016f);
			const FVector Moved = Forward(Then) - Forward(Over);
			TestTrue(TEXT("right still moves the view right, upside down"), (Moved | Right(Over)) > 0.0);
			TestEqual(TEXT("by the input's 6.6 deg"), AngleDeg(Forward(Over), Forward(Then)), 6.6, 1e-3);
		});
		It("turns about the view's own up near the top, so the picture pans and never spins", [this]()
		{
			C.FreeLookYawLimit = 180.f;
			C.FreeLookPitchLimit = 180.f;
			const FFlightFreeLook Top = Step(FFlightFreeLook(), FVector2D::ZeroVector, FVector2D(0.0, 1.0), true, 90.f / 140.f);
			const FFlightFreeLook Then = Step(Top, FVector2D::ZeroVector, FVector2D(1.0, 0.0), true, 0.1f);
			TestEqual(TEXT("the view turns the stick's 14 deg"), AngleDeg(Forward(Top), Forward(Then)), 14.0, 1e-3);
			TestEqual(TEXT("about its own up, which stays put"), AngleDeg(Up(Top), Up(Then)), 0.0, 1e-3);
		});
		It("comes back from a held view softly, the shorter way, and ends exactly centred", [this]()
		{
			for (const bool bOrbit : { false, true })
			{
				C.FreeLookYawLimit = bOrbit ? 180.f : 170.f;
				C.FreeLookPitchLimit = bOrbit ? 180.f : 80.f;
				const TCHAR* Mode = bOrbit ? TEXT("orbit") : TEXT("limits");
				for (const double From : { 170.0, -150.0 })
				{
					FFlightFreeLook Look = At(From, 0.0);
					const double Before = TurnedDeg(Look);
					Look = Step(Look, FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 120.f);
					TestTrue(*FString::Printf(TEXT("%s from %.0f: a soft start, %.3f deg in the first 1/120 s"), Mode, From, Before - TurnedDeg(Look)),
						Before - TurnedDeg(Look) < 0.5);
					double Last = TurnedDeg(Look);
					bool bShorterWay = true;
					for (int32 Frame = 0; Frame < 360; ++Frame)
					{
						Look = Step(Look, FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 120.f);
						bShorterWay &= TurnedDeg(Look) <= Last + 1e-9 && FMath::Sign(Look.Offset.X) != -FMath::Sign(From);
						Last = TurnedDeg(Look);
					}
					TestTrue(*FString::Printf(TEXT("%s from %.0f: always closer, never round the long way"), Mode, From), bShorterWay);
					TestTrue(*FString::Printf(TEXT("%s from %.0f: exactly centred after 3 s"), Mode, From),
						Look.Rotation == FQuat::Identity && Look.Offset.IsZero() && Look.RateDegS.IsZero());
				}
				const FFlightFreeLook Long = Step(At(40.0, -20.0), FVector2D::ZeroVector, FVector2D::ZeroVector, false, 10.f);
				TestTrue(*FString::Printf(TEXT("%s: a long frame lands on centre"), Mode), Long.Rotation == FQuat::Identity && Long.Offset.IsZero());
			}
		});
		It("carries a swing through a stick's dead zone without a jerk", [this]()
		{
			for (const bool bOrbit : { false, true })
			{
				C.FreeLookYawLimit = bOrbit ? 180.f : 170.f;
				C.FreeLookPitchLimit = bOrbit ? 180.f : 80.f;
				// Right for half a second at 60 Hz, two frames in the dead zone while the stick crosses, then left.
				const float Dt = 1.f / 60.f;
				const double InputStepDeg = C.FreeLookStickRate * Dt;
				FFlightFreeLook Look;
				double WorstStep = 0.0;
				const auto Frame = [&](const FVector2D& Stick, bool bLooking)
				{
					const FVector Was = Forward(Look);
					Look = Step(Look, FVector2D::ZeroVector, Stick, bLooking, Dt);
					WorstStep = FMath::Max(WorstStep, AngleDeg(Was, Forward(Look)));
				};
				for (int32 I = 0; I < 30; ++I) { Frame(FVector2D(1.0, 0.0), true); }
				Frame(FVector2D::ZeroVector, false);
				Frame(FVector2D::ZeroVector, false);
				for (int32 I = 0; I < 30; ++I) { Frame(FVector2D(-1.0, 0.0), true); }
				TestTrue(*FString::Printf(TEXT("%s: the view never turns faster than the stick: %.2f deg a frame, the stick %.2f"),
					bOrbit ? TEXT("orbit") : TEXT("limits"), WorstStep, InputStepDeg), WorstStep <= InputStepDeg + 1e-6);
			}
		});
		It("carries a combined orbit swing on through the release with no kink and no roll", [this]()
		{
			// The stick turns a turned view across its own axis, then lets go at once. The view's turn carries on the
			// way it was going (the spring's pull home bends it a little) and the picture does not start to roll.
			C.FreeLookYawLimit = 180.f;
			C.FreeLookPitchLimit = 180.f;
			const float Dt = 1.f / 120.f;
			struct FCase { const TCHAR* What; FFlightFreeLook From; FVector2D Stick; };
			const FFlightFreeLook OverTheTop = Step(FFlightFreeLook(), FVector2D::ZeroVector, FVector2D(0.0, 1.0), true, 120.f / 140.f);
			for (const FCase& Case : { FCase{ TEXT("right 45, then up"), At(45.0, 0.0), FVector2D(0.0, 1.0) },
				FCase{ TEXT("right 90, then up"), At(90.0, 0.0), FVector2D(0.0, 1.0) },
				FCase{ TEXT("right 150, then up"), At(150.0, 0.0), FVector2D(0.0, 1.0) },
				FCase{ TEXT("up 120 over the top, then right"), OverTheTop, FVector2D(1.0, 0.0) } })
			{
				FFlightFreeLook Look = Case.From;
				FFlightFreeLook Was = Look;
				for (int32 Frame = 0; Frame < 36; ++Frame)
				{
					Was = Look;
					Look = Step(Look, FVector2D::ZeroVector, Case.Stick, true, Dt);
				}
				const FVector Looking = TurnRateDegS(Was, Look, Dt);
				const FFlightFreeLook Released = Step(Look, FVector2D::ZeroVector, FVector2D::ZeroVector, false, Dt);
				const FVector Returning = TurnRateDegS(Look, Released, Dt);
				const double Bend = AngleDeg(Looking, Returning);
				const double RollRate = FMath::Abs(Returning | Forward(Released));
				TestTrue(*FString::Printf(TEXT("%s: the turn bends %.1f deg at the release"), Case.What, Bend), Bend < 20.0);
				TestTrue(*FString::Printf(TEXT("%s: the picture rolls at %.1f deg/s"), Case.What, RollRate), RollRate < 20.0);
			}
		});
		It("starts a mouse release from rest, however the mouse was moving", [this]()
		{
			// The mouse has already stopped the view where the hand stopped: letting go of the button mid-sweep comes
			// back as softly as from a held view.
			for (const bool bOrbit : { false, true })
			{
				C.FreeLookYawLimit = bOrbit ? 180.f : 170.f;
				C.FreeLookPitchLimit = bOrbit ? 180.f : 80.f;
				const float Dt = 1.f / 120.f;
				const FFlightFreeLook Swept = Step(At(30.0, -15.0), FVector2D(5.0, 2.0), FVector2D::ZeroVector, true, Dt);
				const FFlightFreeLook Released = Step(Swept, FVector2D::ZeroVector, FVector2D::ZeroVector, false, Dt);
				const double Moved = AngleDeg(Forward(Swept), Forward(Released));
				TestTrue(*FString::Printf(TEXT("%s: the first return frame turns %.3f deg"), bOrbit ? TEXT("orbit") : TEXT("limits"), Moved),
					Moved < 0.25);
			}
		});
		It("keeps where the view looks when a tuning edit switches the mode", [this]()
		{
			// Orbit to turntable: over the top and upside down, then the pitch limit drops to 80.
			C.FreeLookYawLimit = 180.f;
			C.FreeLookPitchLimit = 180.f;
			const float Dt = 1.f / 120.f;
			const FFlightFreeLook Over = Step(FFlightFreeLook(), FVector2D::ZeroVector, FVector2D(0.0, 1.0), true, 120.f / 140.f);
			C.FreeLookPitchLimit = 80.f;
			const FFlightFreeLook Held = Step(Over, FVector2D::ZeroVector, FVector2D::ZeroVector, true, Dt);
			TestEqual(TEXT("the view still looks the same way"), AngleDeg(Forward(Over), Forward(Held)), 0.0, 1e-6);
			TestTrue(*FString::Printf(TEXT("and stands upright: up %s"), *Up(Held).ToString()), Up(Held).Z > 0.0);
			ExpectNear(TEXT("read as a yaw and a pitch"), Held.Offset, FVector2D(180.0, 60.0));

			// Turntable to orbit mid-return: a stick swing right is let go, then both limits go to 180. The swing's yaw
			// rate is no rotation vector rate, so the orbit starts its return from rest rather than rolling the picture.
			C.FreeLookYawLimit = 170.f;
			C.FreeLookPitchLimit = 80.f;
			const FFlightFreeLook Swung = Step(At(60.0, 20.0), FVector2D::ZeroVector, FVector2D(1.0, 0.0), true, Dt);
			const FFlightFreeLook Turning = Step(Swung, FVector2D::ZeroVector, FVector2D::ZeroVector, false, Dt);
			C.FreeLookYawLimit = 180.f;
			C.FreeLookPitchLimit = 180.f;
			const FFlightFreeLook Orbiting = Step(Turning, FVector2D::ZeroVector, FVector2D::ZeroVector, false, Dt);
			FFlightFreeLook AtRest = Turning;
			AtRest.RateDegS = FVector::ZeroVector;
			AtRest.bOrbit = true;
			const FFlightFreeLook FromRest = Step(AtRest, FVector2D::ZeroVector, FVector2D::ZeroVector, false, Dt);
			TestTrue(TEXT("the orbit's return starts from rest, as from a held view"), Orbiting.Rotation.Equals(FromRest.Rotation, 1e-12));
			const FVector Rate = TurnRateDegS(Turning, Orbiting, Dt);
			TestTrue(*FString::Printf(TEXT("so the picture barely rolls: %.2f deg/s"), FMath::Abs(Rate | Forward(Orbiting))),
				FMath::Abs(Rate | Forward(Orbiting)) < 10.0);
		});
		It("brings back a view a lowered limit left outside it, without a jump to the limit", [this]()
		{
			const FFlightFreeLook Up60 = At(0.0, 60.0);
			C.FreeLookPitchLimit = 30.f;
			const FFlightFreeLook Released = Step(Up60, FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 120.f);
			TestTrue(*FString::Printf(TEXT("still about 60 up: %.3f"), Released.Offset.Y), Released.Offset.Y > 59.5);
			FFlightFreeLook Look = Released;
			for (int32 Frame = 0; Frame < 360; ++Frame)
			{
				Look = Step(Look, FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 120.f);
			}
			TestTrue(TEXT("and home in the end"), Look.Rotation == FQuat::Identity);
		});
		It("shares the camera roll by how far the view looks along the nose, from any side", [this]()
		{
			TestEqual(TEXT("centred: the whole roll, exactly"), FlightLookMath::CameraRollShare(FQuat::Identity), 1.0);
			TestEqual(TEXT("looking straight across"), FlightLookMath::CameraRollShare(FRotator(0.0, 90.0, 0.0).Quaternion()), 0.0, 1e-9);
			TestEqual(TEXT("looking back"), FlightLookMath::CameraRollShare(FRotator(0.0, 180.0, 0.0).Quaternion()), -1.0, 1e-9);
			TestEqual(TEXT("straight up"), FlightLookMath::CameraRollShare(FRotator(90.0, 0.0, 0.0).Quaternion()), 0.0, 1e-9);
			// Over the top the view looks back upside down: its right is the ship's right, yet the ship's roll turns the
			// other way about the view, so the picture banks the other way.
			TestEqual(TEXT("over the top, looking back upside down"), FlightLookMath::CameraRollShare(FRotator(180.0, 0.0, 0.0).Quaternion()), -1.0, 1e-9);
			TestEqual(TEXT("upside down, looking forward"),
				FlightLookMath::CameraRollShare(FRotator(180.0, 0.0, 0.0).Quaternion() * FRotator(0.0, 180.0, 0.0).Quaternion()), 1.0, 1e-9);
		});
		It("composes free look on the arm's mesh yaw", [this]()
		{
			const FRotator R = FlightLookMath::ArmRotation(FRotator(10.0, -20.0, 0.0).Quaternion(), 90.f);
			TestEqual(TEXT("pitch"), R.Pitch, 10.0, 1e-6);
			TestEqual(TEXT("yaw"), R.Yaw, 70.0, 1e-6);
			TestEqual(TEXT("roll"), R.Roll, 0.0, 1e-6);
		});
		It("eases the FOV toward base plus the afterburner bonus", [this]()
		{
			TestEqual(TEXT("afterburner, long frame"), FlightLookMath::UpdateFOV(90.f, true, 10.f, C), 104.f, 1e-4f);
			TestEqual(TEXT("back to base"), FlightLookMath::UpdateFOV(104.f, false, 10.f, C), 90.f, 1e-4f);
			TestEqual(TEXT("an eighth of a second"), FlightLookMath::UpdateFOV(90.f, true, 0.125f, C), 97.f, 1e-4f);
			C.BaseFOV = 500.f;
			TestEqual(TEXT("clamped"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C), 170.f, 1e-4f);
		});
		It("leaves the FOV rule alone without an override", [this]()
		{
			TestEqual(TEXT("the afterburner rule still says 97"), FlightLookMath::UpdateFOV(90.f, true, 0.125f, C), 97.f, 1e-4f);
		});
		It("eases the FOV toward a gameplay override, past the afterburner bonus", [this]()
		{
			const float From90 = FlightLookMath::UpdateFOV(90.f, true, 0.125f, C, 75.f);
			TestEqual(TEXT("an eighth of a second toward 75"), From90, 82.5f, 1e-4f);
		});
		It("clamps an override to the camera limits", [this]()
		{
			TestEqual(TEXT("below the minimum"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C, 5.f), FlightCoreLimits::MinCameraFOV, 1e-4f);
			TestEqual(TEXT("above the maximum"), FlightLookMath::UpdateFOV(90.f, false, 10.f, C, 200.f), FlightCoreLimits::MaxCameraFOV, 1e-4f);
		});
	});
}

#endif
