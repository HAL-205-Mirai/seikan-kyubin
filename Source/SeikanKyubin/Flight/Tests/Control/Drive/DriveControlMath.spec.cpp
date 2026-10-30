#include "Misc/AutomationTest.h"
#include "Flight/Control/Drive/DriveControlMath.h"
#include "Flight/Control/FlightMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDriveControlMathSpec, "FCS.Flight.Control.Drive.DriveControlMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FDriveControlParams D;
	FJetControlParams J;
	FShipFlightParams P;

	void ExpectNear(const TCHAR* What, const FVector& Actual, const FVector& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	void ExpectNear(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	static FDriveCommand Command(float Turn, float Thrust, const FVector2D& Aim = FVector2D::ZeroVector)
	{
		FDriveCommand Cmd;
		Cmd.Turn = Turn;
		Cmd.Thrust = Thrust;
		Cmd.Aim = Aim;
		return Cmd;
	}

	/** Target angular velocity for a ship that is not rotating yet. */
	FVector Target(const FQuat& ControlWorld, const FDriveCommand& Cmd) const
	{
		return DriveMath::TargetAngVelWorld(ControlWorld, FVector::ZeroVector, Cmd, D, J);
	}

	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

	static double HeadingDeg(const FQuat& Q)
	{
		const FVector Forward = Q.GetForwardVector();
		return FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
	}

	/** Pitch and roll extremes seen while spinning. */
	struct FAttitudeTrace
	{
		double MaxAbsRoll = 0.0;
		double MinPitch = 180.0;
		double MaxPitch = -180.0;
	};

	/** Rotation only, driven by DriveMath::AngularAccelWorld at 120 Hz; returns the final world angular velocity. */
	FVector Spin(FQuat& ControlWorld, FVector AngVelWorld, const FDriveCommand& Cmd, float Seconds, FAttitudeTrace* Trace = nullptr) const
	{
		const float Dt = 1.f / 120.f;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			AngVelWorld += DriveMath::AngularAccelWorld(ControlWorld, AngVelWorld, Cmd, D, J) * Dt;
			ControlWorld = FlightMath::IntegrateRotation(ControlWorld, AngVelWorld, Dt);
			if (Trace)
			{
				float Pitch = 0.f;
				float Roll = 0.f;
				FlightMath::PitchRollDeg(ControlWorld, Pitch, Roll);
				Trace->MaxAbsRoll = FMath::Max<double>(Trace->MaxAbsRoll, FMath::Abs(Roll));
				Trace->MinPitch = FMath::Min<double>(Trace->MinPitch, Pitch);
				Trace->MaxPitch = FMath::Max<double>(Trace->MaxPitch, Pitch);
			}
		}
		return AngVelWorld;
	}

	static float PitchOf(const FQuat& Q)
	{
		float Pitch = 0.f;
		float Roll = 0.f;
		FlightMath::PitchRollDeg(Q, Pitch, Roll);
		return Pitch;
	}

	static float RollOf(const FQuat& Q)
	{
		float Pitch = 0.f;
		float Roll = 0.f;
		FlightMath::PitchRollDeg(Q, Pitch, Roll);
		return Roll;
	}

END_DEFINE_SPEC(FDriveControlMathSpec)

void FDriveControlMathSpec::Define()
{
	BeforeEach([this]()
	{
		D = FDriveControlParams();
		J = FJetControlParams();
		P = FShipFlightParams();
	});

	Describe("Input", [this]()
	{
		It("drives and turns with the left stick through the shared deadzone and curve", [this]()
		{
			FDriveRawInput Raw;
			Raw.Move = FVector2D(0.0, 1.0);
			FDriveCommand Cmd = DriveMath::ShapeInput(Raw, P);
			TestEqual(TEXT("full forward thrust"), Cmd.Thrust, 1.f, 1e-4f);
			TestEqual(TEXT("no turn"), Cmd.Turn, 0.f, 1e-4f);

			Raw.Move = FVector2D(-0.6, 0.0);
			Cmd = DriveMath::ShapeInput(Raw, P);
			TestEqual(TEXT("left turn is shaped"), Cmd.Turn,
				FlightMath::ShapeAxis(static_cast<float>(Raw.Move.X), P.StickDeadzone, P.StickExponent), 1e-4f);
			TestTrue(TEXT("left turn is negative"), Cmd.Turn < 0.f);

			Raw.Move = FVector2D(0.1, -0.05);
			Cmd = DriveMath::ShapeInput(Raw, P);
			TestEqual(TEXT("deadzone turn"), Cmd.Turn, 0.f);
			TestEqual(TEXT("deadzone thrust"), Cmd.Thrust, 0.f);
		});

		It("shapes turn and thrust as separate axes, so a keyboard diagonal gives both in full", [this]()
		{
			FDriveRawInput Raw;
			Raw.Move = FVector2D(-1.0, 1.0); // W + A on the cumulative IA_DriveMove
			FDriveCommand Cmd = DriveMath::ShapeInput(Raw, P);
			TestEqual(TEXT("W+A turn"), Cmd.Turn, -1.f, 1e-4f);
			TestEqual(TEXT("W+A thrust"), Cmd.Thrust, 1.f, 1e-4f);

			// Each axis has its own deadzone: a little sideways drift while pushing forward does not turn.
			Raw.Move = FVector2D(0.1, 1.0);
			Cmd = DriveMath::ShapeInput(Raw, P);
			TestEqual(TEXT("drift turn"), Cmd.Turn, 0.f);
			TestEqual(TEXT("drift thrust"), Cmd.Thrust, 1.f, 1e-4f);
		});

		It("aims with the right stick or the mouse, whichever is larger per axis", [this]()
		{
			FDriveRawInput Raw;
			Raw.Look = FVector2D(0.0, 0.8);
			Raw.LookMouse = FVector2D(4.0, 2.0);
			const FDriveCommand Cmd = DriveMath::ShapeInput(Raw, P);
			const FVector2D Stick = FlightMath::ShapeStick(Raw.Look, P.StickDeadzone, P.StickExponent);
			ExpectNear(TEXT("aim"), Cmd.Aim, FVector2D(4.0 * P.MouseSensitivity, Stick.Y));
		});

		It("hands only the throttle and the afterburner to the Jet pilot", [this]()
		{
			FDriveRawInput Raw;
			Raw.Move = FVector2D(1.0, 1.0);
			Raw.Look = FVector2D(1.0, 1.0);
			Raw.LookMouse = FVector2D(5.0, 5.0);
			Raw.Throttle = -0.7f;
			Raw.bAfterburner = true;
			const FJetRawInput Jet = DriveMath::JetInput(Raw);
			TestEqual(TEXT("throttle"), Jet.Throttle, -0.7f);
			TestTrue(TEXT("afterburner"), Jet.bAfterburner);
			TestEqual(TEXT("pitch"), Jet.Pitch, 0.f);
			TestEqual(TEXT("roll"), Jet.Roll, 0.f);
			TestEqual(TEXT("yaw"), Jet.Yaw, 0.f);
			TestFalse(TEXT("auto level"), Jet.bAutoLevel);
			TestFalse(TEXT("free look"), Jet.bFreeLook);
			ExpectNear(TEXT("mouse look"), Jet.Look, FVector2D::ZeroVector);
			ExpectNear(TEXT("stick look"), Jet.LookStick, FVector2D::ZeroVector);
		});
	});

	Describe("Stick thrust", [this]()
	{
		It("pushes along the nose in proportion to the stick", [this]()
		{
			TestEqual(TEXT("full"), DriveMath::StickThrustAccel(1.f, 50.0, D), 10.0, 1e-6);
			TestEqual(TEXT("half"), DriveMath::StickThrustAccel(0.5f, 0.0, D), 5.0, 1e-6);
			TestEqual(TEXT("none"), DriveMath::StickThrustAccel(0.f, 50.0, D), 0.0, 1e-6);
		});

		It("brakes with full force while moving forward", [this]()
		{
			TestEqual(TEXT("fast"), DriveMath::StickThrustAccel(-1.f, 50.0, D), -10.0, 1e-6);
			TestEqual(TEXT("at rest"), DriveMath::StickThrustAccel(-1.f, 0.0, D), -10.0, 1e-6);
		});

		It("fades the reverse thrust out at MaxReverseSpeed", [this]()
		{
			TestEqual(TEXT("half reverse speed"), DriveMath::StickThrustAccel(-1.f, -5.0, D), -5.0, 1e-6);
			TestEqual(TEXT("at the limit"), DriveMath::StickThrustAccel(-1.f, -10.0, D), 0.0, 1e-6);
			TestEqual(TEXT("past the limit"), DriveMath::StickThrustAccel(-1.f, -20.0, D), 0.0, 1e-6);
			TestEqual(TEXT("forward stick while reversing is not faded"), DriveMath::StickThrustAccel(1.f, -20.0, D), 10.0, 1e-6);
		});

		It("survives MaxReverseSpeed below its floor", [this]()
		{
			D.MaxReverseSpeed = 0.f;
			const double Accel = DriveMath::StickThrustAccel(-1.f, -0.5, D);
			TestTrue(TEXT("finite"), FMath::IsFinite(Accel));
			TestEqual(TEXT("floored at MinReferenceSpeed"), Accel, -5.0, 1e-6);
		});

		It("adds the stick thrust to the Jet translation law along the nose", [this]()
		{
			const FQuat Q = FQuat(FRotator(20.0, 70.0, 0.0));
			const FVector Velocity(3000.0, 1000.0, -500.0);
			FJetCommand Jet;
			Jet.Throttle = 0.4f;
			const float Dt = 1.f / 120.f;
			const FVector JetOnly = JetMath::LinearAccelWorld(Q, Velocity, true, Jet, J, P, Dt);
			ExpectNear(TEXT("no stick"), DriveMath::LinearAccelWorld(Q, Velocity, true, Jet, Command(0.f, 0.f), J, D, P, Dt), JetOnly, 1e-2);
			ExpectNear(TEXT("full forward"), DriveMath::LinearAccelWorld(Q, Velocity, true, Jet, Command(0.f, 1.f), J, D, P, Dt),
				JetOnly + Q.GetForwardVector() * 1000.0, 1e-2);
		});

		It("cuts the engine's thrust in proportion to the back stick, keeping the throttle setting", [this]()
		{
			TestEqual(TEXT("idle stick"), DriveMath::EngineThrustScale(0.f), 1.0);
			TestEqual(TEXT("forward stick"), DriveMath::EngineThrustScale(0.7f), 1.0);
			TestEqual(TEXT("half back"), DriveMath::EngineThrustScale(-0.5f), 0.5);
			TestEqual(TEXT("full back"), DriveMath::EngineThrustScale(-1.f), 0.0);
			TestEqual(TEXT("past full back"), DriveMath::EngineThrustScale(-2.f), 0.0);

			// Moving forward at full throttle and afterburner, half back: half the engine's thrust goes, and the brake adds on.
			const FQuat Q = FQuat(FRotator(0.0, 40.0, 0.0));
			const FVector Velocity = Q.GetForwardVector() * 5000.0;
			FJetCommand Jet;
			Jet.Throttle = 1.f;
			Jet.bAfterburner = true;
			const float Dt = 1.f / 120.f;
			const FVector JetOnly = JetMath::LinearAccelWorld(Q, Velocity, true, Jet, J, P, Dt);
			const double Engine = JetMath::ThrustAccel(1.f, true, J);
			ExpectNear(TEXT("half back"), DriveMath::LinearAccelWorld(Q, Velocity, true, Jet, Command(0.f, -0.5f), J, D, P, Dt),
				JetOnly + Q.GetForwardVector() * ((-0.5 * Engine - 5.0) * FlightMath::CmPerMeter), 1e-2);
		});

		It("slows the ship with the back stick even at full throttle", [this]()
		{
			// Gravity off, level at 85 m/s, throttle held at 1, full back for 3 s.
			FVector Velocity(8500.0, 0.0, 0.0);
			FJetCommand Jet;
			Jet.Throttle = 1.f;
			const float Dt = 1.f / 120.f;
			for (int32 Step = 0; Step < 360; ++Step)
			{
				Velocity += DriveMath::LinearAccelWorld(FQuat::Identity, Velocity, false, Jet, Command(0.f, -1.f), J, D, P, Dt) * Dt;
			}
			const double Speed = Velocity.X / FlightMath::CmPerMeter;
			TestTrue(*FString::Printf(TEXT("speed %.2f m/s, down by over 30 from 85"), Speed), Speed < 55.0);
		});

		It("reverses slowly and settles just under MaxReverseSpeed", [this]()
		{
			// Gravity off, idle throttle, full back from rest for 10 s.
			FVector Velocity = FVector::ZeroVector;
			const float Dt = 1.f / 120.f;
			for (int32 Step = 0; Step < 1200; ++Step)
			{
				Velocity += DriveMath::LinearAccelWorld(FQuat::Identity, Velocity, false, FJetCommand(), Command(0.f, -1.f), J, D, P, Dt) * Dt;
			}
			const double Backward = -Velocity.X / FlightMath::CmPerMeter;
			TestTrue(*FString::Printf(TEXT("backward %.3f m/s in (9, 10)"), Backward), Backward > 9.0 && Backward < 10.0);
		});
	});

	Describe("Rotation target", [this]()
	{
		It("commands nothing when level and idle", [this]()
		{
			ExpectNear(TEXT("level"), Target(FQuat(FRotator(0.0, 35.0, 0.0)), FDriveCommand()), FVector::ZeroVector);
			ExpectNear(TEXT("pitched 30"), Target(FQuat(FRotator(30.0, -120.0, 0.0)), FDriveCommand()), FVector::ZeroVector);
		});

		It("turns flat about world up with the left stick", [this]()
		{
			const double Rate = FMath::DegreesToRadians(60.0);
			ExpectNear(TEXT("right, level"), Target(FQuat::Identity, Command(1.f, 0.f)), FVector(0.0, 0.0, Rate));
			ExpectNear(TEXT("left, pitched and yawed"), Target(FQuat(FRotator(30.0, 45.0, 0.0)), Command(-1.f, 0.f)), FVector(0.0, 0.0, -Rate));
		});

		It("adds the aim yaw about world up", [this]()
		{
			ExpectNear(TEXT("turn + aim"), Target(FQuat::Identity, Command(1.f, 0.f, FVector2D(1.0, 0.0))),
				FVector(0.0, 0.0, FMath::DegreesToRadians(150.0)));
			ExpectNear(TEXT("aim left"), Target(FQuat::Identity, Command(0.f, 0.f, FVector2D(-1.0, 0.0))),
				FVector(0.0, 0.0, FMath::DegreesToRadians(-90.0)));
		});

		It("pitches the nose up about the level right axis", [this]()
		{
			const double Rate = FMath::DegreesToRadians(70.0);
			// Heading +X: right is +Y, and nose up is negative about it.
			ExpectNear(TEXT("heading X"), Target(FQuat::Identity, Command(0.f, 0.f, FVector2D(0.0, 1.0))), FVector(0.0, -Rate, 0.0));
			// Heading +Y: right is -X.
			ExpectNear(TEXT("heading Y"), Target(FQuat(FRotator(0.0, 90.0, 0.0)), Command(0.f, 0.f, FVector2D(0.0, 1.0))), FVector(Rate, 0.0, 0.0));
		});

		It("flips the aim pitch with its own invert, not the Outer Wilds one", [this]()
		{
			const FVector NoseUp(0.0, -FMath::DegreesToRadians(70.0), 0.0);
			P.bInvertPitch = true;
			ExpectNear(TEXT("Outer Wilds invert ignored"), Target(FQuat::Identity, Command(0.f, 0.f, FVector2D(0.0, 1.0))), NoseUp);
			P.bInvertPitch = false;
			D.bInvertPitch = true;
			ExpectNear(TEXT("Drive invert"), Target(FQuat::Identity, Command(0.f, 0.f, FVector2D(0.0, 1.0))), -NoseUp);
		});

		It("slows the pitch to a stop at MaxPitch and pulls back past it", [this]()
		{
			const FVector2D Up(0.0, 1.0);
			const FVector2D Down(0.0, -1.0);
			const auto PitchRateDeg = [this](double PitchDeg, const FVector2D& Aim)
			{
				// Heading +X: the pitch rate is minus the Y component.
				return -FMath::RadiansToDegrees(Target(FQuat(FRotator(PitchDeg, 0.0, 0.0)), Command(0.f, 0.f, Aim)).Y);
			};
			TestEqual(TEXT("75 up"), PitchRateDeg(75.0, Up), 12.5, 1e-3);
			TestEqual(TEXT("80 up"), PitchRateDeg(80.0, Up), 0.0, 1e-3);
			TestEqual(TEXT("75 down is full rate"), PitchRateDeg(75.0, Down), -70.0, 1e-3);
			TestEqual(TEXT("85 idle pulls down"), PitchRateDeg(85.0, FVector2D::ZeroVector), -12.5, 1e-3);
			TestEqual(TEXT("-75 down"), PitchRateDeg(-75.0, Down), -12.5, 1e-3);
			TestEqual(TEXT("-85 idle pulls up"), PitchRateDeg(-85.0, FVector2D::ZeroVector), 12.5, 1e-3);
		});

		It("leads the limit by the current pitch rate over ControlInterpSpeed", [this]()
		{
			// Heading +X, nose rising at 50 deg/s (negative about +Y): the limit sees 60 + 50 / 5 = 70.
			const FVector Rising(0.0, FMath::DegreesToRadians(-50.0), 0.0);
			const FVector W = DriveMath::TargetAngVelWorld(FQuat(FRotator(60.0, 0.0, 0.0)), Rising, Command(0.f, 0.f, FVector2D(0.0, 1.0)), D, J);
			TestEqual(TEXT("60 rising at 50"), -FMath::RadiansToDegrees(W.Y), 25.0, 1e-3);
			// A flat turn is not a pitch rate: it leaves the limit alone.
			const FVector Turning(0.0, 0.0, FMath::DegreesToRadians(60.0));
			const FVector W2 = DriveMath::TargetAngVelWorld(FQuat(FRotator(75.0, 0.0, 0.0)), Turning, Command(0.f, 0.f, FVector2D(0.0, 1.0)), D, J);
			TestEqual(TEXT("75 turning"), -FMath::RadiansToDegrees(W2.Y), 12.5, 1e-3);
		});

		It("clamps MaxPitch to FlightParamLimits::MaxDrivePitch", [this]()
		{
			D.MaxPitch = 120.f;
			const FVector W = Target(FQuat(FRotator(84.0, 0.0, 0.0)), Command(0.f, 0.f, FVector2D(0.0, 1.0)));
			TestEqual(TEXT("1 deg from 85"), -FMath::RadiansToDegrees(W.Y), 2.5, 1e-3);
		});

		It("rolls a banked ship back to level about its nose", [this]()
		{
			// Right wing down 20: roll left at 20 x LevelGain, positive about the nose.
			ExpectNear(TEXT("right bank 20"), Target(RollRight(20.0), FDriveCommand()), FVector(FMath::DegreesToRadians(50.0), 0.0, 0.0));
		});

		It("stays finite straight up, straight down and upside down", [this]()
		{
			const TArray<FQuat> Starts = {
				FQuat(FRotator(90.0, 0.0, 0.0)),
				FQuat(FRotator(-90.0, 30.0, 0.0)),
				RollRight(180.0),
				FQuat(FRotator(90.0, 0.0, 0.0)) * RollRight(180.0),
			};
			for (int32 Index = 0; Index < Starts.Num(); ++Index)
			{
				const FVector W = Target(Starts[Index], Command(1.f, 0.f, FVector2D(1.0, 1.0)));
				TestFalse(*FString::Printf(TEXT("start %d finite"), Index), W.ContainsNaN());
			}
		});
	});

	Describe("Rotation (simulated)", [this]()
	{
		It("turns full left for 2 s with the wings level", [this]()
		{
			for (const double StartPitch : { 0.0, 30.0 })
			{
				FQuat Q = FQuat(FRotator(StartPitch, 0.0, 0.0));
				FAttitudeTrace Trace;
				Spin(Q, FVector::ZeroVector, Command(-1.f, 0.f), 2.f, &Trace);
				const double Heading = HeadingDeg(Q);
				TestTrue(*FString::Printf(TEXT("pitch %.0f: heading %.2f turned left past 90"), StartPitch, Heading), Heading < -90.0 && Heading > -120.0);
				TestTrue(*FString::Printf(TEXT("pitch %.0f: roll stayed under 0.5, max %.3f"), StartPitch, Trace.MaxAbsRoll), Trace.MaxAbsRoll < 0.5);
				TestTrue(*FString::Printf(TEXT("pitch %.0f: pitch held, %.3f..%.3f"), StartPitch, Trace.MinPitch, Trace.MaxPitch),
					Trace.MinPitch > StartPitch - 0.5 && Trace.MaxPitch < StartPitch + 0.5);
			}
		});

		It("holds the nose at MaxPitch while the stick stays pulled", [this]()
		{
			for (const double Sign : { 1.0, -1.0 })
			{
				FQuat Q = FQuat::Identity;
				FAttitudeTrace Trace;
				const FVector W = Spin(Q, FVector::ZeroVector, Command(0.f, 0.f, FVector2D(0.0, Sign)), 5.f, &Trace);
				const double Peak = Sign > 0.0 ? Trace.MaxPitch : -Trace.MinPitch;
				TestTrue(*FString::Printf(TEXT("sign %.0f: peak %.3f does not overshoot"), Sign, Peak), Peak < 80.5);
				TestEqual(*FString::Printf(TEXT("sign %.0f: settles at the limit"), Sign), static_cast<double>(PitchOf(Q)), 80.0 * Sign, 0.5);
				TestTrue(*FString::Printf(TEXT("sign %.0f: wings level"), Sign), Trace.MaxAbsRoll < 0.5);
				TestTrue(*FString::Printf(TEXT("sign %.0f: settled"), Sign), FMath::RadiansToDegrees(W.Size()) < 1.0);
			}
		});

		It("levels and brings the nose inside the limit from any attitude", [this]()
		{
			const TArray<FQuat> Starts = {
				RollRight(180.0),
				RollRight(-90.0),
				FQuat(FRotator(30.0, 0.0, 0.0)) * RollRight(120.0),
				FQuat(FRotator(89.0, 0.0, 0.0)),
				FQuat(FRotator(90.0, 20.0, 0.0)),
				FQuat(FRotator(-90.0, 0.0, 0.0)) * RollRight(45.0),
				FQuat(FRotator(-60.0, 45.0, 0.0)) * RollRight(-100.0),
			};
			for (int32 Index = 0; Index < Starts.Num(); ++Index)
			{
				FQuat Q = Starts[Index];
				const FVector W = Spin(Q, FVector::ZeroVector, FDriveCommand(), 4.f);
				TestFalse(*FString::Printf(TEXT("start %d finite"), Index), W.ContainsNaN() || Q.ContainsNaN());
				TestTrue(*FString::Printf(TEXT("start %d roll %.3f"), Index, RollOf(Q)), FMath::Abs(RollOf(Q)) < 1.0);
				TestTrue(*FString::Printf(TEXT("start %d pitch %.3f"), Index, PitchOf(Q)), FMath::Abs(PitchOf(Q)) < 80.5);
				TestTrue(*FString::Printf(TEXT("start %d settled"), Index), FMath::RadiansToDegrees(W.Size()) < 1.0);
			}
		});

		It("keeps the heading while leveling a pure roll", [this]()
		{
			FQuat Q = FQuat(FRotator(0.0, 30.0, 0.0)) * RollRight(60.0);
			Spin(Q, FVector::ZeroVector, FDriveCommand(), 3.f);
			TestEqual(TEXT("heading"), HeadingDeg(Q), 30.0, 0.5);
		});

		It("uses the Jet rate controller's gain and acceleration cap", [this]()
		{
			// From rest, a full turn command asks for 60 deg/s: the first step is capped at MaxAngularAccel.
			const FVector Alpha = DriveMath::AngularAccelWorld(FQuat::Identity, FVector::ZeroVector, Command(1.f, 0.f), D, J);
			TestEqual(TEXT("yaw accel, deg/s^2"), FMath::RadiansToDegrees(Alpha.Z), FMath::Min(60.0 * J.ControlInterpSpeed, static_cast<double>(J.MaxAngularAccel)), 1e-3);
		});
	});
}

#endif
