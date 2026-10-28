#include "Misc/AutomationTest.h"
#include "Flight/Control/FlightMath.h"
#include "Flight/Control/Jet/JetControlMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FJetControlMathSpec, "FCS.Flight.Control.Jet.JetControlMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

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

	static FJetCommand Throttle(float T, bool bAfterburner = false)
	{
		FJetCommand Cmd;
		Cmd.Throttle = T;
		Cmd.bAfterburner = bAfterburner;
		return Cmd;
	}

	/** Point mass with a fixed nose under gravity and the Jet law, semi-implicit Euler at 120 Hz; returns the velocity in m/s. */
	FVector Fly(const FVector& Nose, FVector Velocity, const FJetCommand& Cmd, float Seconds, const FVector& Gravity = FVector(0.0, 0.0, -9.8)) const
	{
		const float Dt = 1.f / 120.f;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Velocity += (Gravity + JetMath::ControlAccelWorld(Nose, Velocity, Gravity, Cmd, J, Dt)) * Dt;
		}
		return Velocity;
	}

	static double SideslipDeg(const FVector& Nose, const FVector& Velocity)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Nose.GetSafeNormal(), Velocity.GetSafeNormal()), -1.0, 1.0)));
	}

	/** Rotation only, driven by JetMath::AngularAccelWorld at a fixed speed; returns the final world angular velocity. */
	FVector Spin(FQuat& ControlWorld, FVector AngVelWorld, double SpeedMs, const FJetCommand& Cmd, float Seconds) const
	{
		const float Dt = 1.f / 120.f;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			AngVelWorld += JetMath::AngularAccelWorld(ControlWorld, AngVelWorld, SpeedMs, Cmd, J) * Dt;
			ControlWorld = FlightMath::IntegrateRotation(ControlWorld, AngVelWorld, Dt);
		}
		return AngVelWorld;
	}

	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

END_DEFINE_SPEC(FJetControlMathSpec)

void FJetControlMathSpec::Define()
{
	BeforeEach([this]()
	{
		J = FJetControlParams();
		P = FShipFlightParams();
	});

	Describe("Input", [this]()
	{
		It("clamps opposing or stacked inputs to one full deflection", [this]()
		{
			FJetRawInput Raw;
			Raw.Pitch = 2.f;     // W and the stick together accumulate past 1
			Raw.Roll = 0.f;      // A and D cancel before shaping
			Raw.Throttle = -2.f; // Ctrl and LT together
			const FJetInput In = JetMath::ShapeInput(Raw, P);
			TestEqual(TEXT("pitch"), In.Pitch, 1.f, 1e-6f);
			TestEqual(TEXT("roll"), In.Roll, 0.f, 1e-6f);
			TestEqual(TEXT("throttle"), In.ThrottleInput, -1.f, 1e-6f);
		});
		It("applies the trigger deadzone to the throttle and passes the buttons", [this]()
		{
			FJetRawInput Raw;
			Raw.Throttle = 0.04f;
			Raw.bAfterburner = true;
			Raw.bAutoLevel = true;
			const FJetInput In = JetMath::ShapeInput(Raw, P);
			TestEqual(TEXT("throttle in deadzone"), In.ThrottleInput, 0.f, 1e-6f);
			TestTrue(TEXT("afterburner"), In.bAfterburner);
			TestTrue(TEXT("auto-level"), In.bAutoLevel);
			Raw.Throttle = -0.525f; // (0.525 - 0.05) / 0.95 = 0.5
			TestEqual(TEXT("throttle down half"), JetMath::ShapeInput(Raw, P).ThrottleInput, -0.5f, 1e-5f);
		});
	});

	Describe("Throttle", [this]()
	{
		It("moves at ThrottleChangeRate, clamps and holds", [this]()
		{
			TestEqual(TEXT("up"), JetMath::UpdateThrottle(0.5f, 1.f, 0.1f, J), 0.55f, 1e-6f);
			TestEqual(TEXT("down"), JetMath::UpdateThrottle(0.5f, -1.f, 0.1f, J), 0.45f, 1e-6f);
			TestEqual(TEXT("hold"), JetMath::UpdateThrottle(0.5f, 0.f, 10.f, J), 0.5f, 1e-6f);
			TestEqual(TEXT("clamp high after a long frame"), JetMath::UpdateThrottle(0.9f, 1.f, 10.f, J), 1.f, 1e-6f);
			TestEqual(TEXT("clamp low"), JetMath::UpdateThrottle(0.1f, -1.f, 10.f, J), 0.f, 1e-6f);
		});
		It("derives the throttle from forward speed", [this]()
		{
			TestEqual(TEXT("half"), JetMath::ThrottleForSpeed(60.0, J), 0.5f, 1e-6f);
			TestEqual(TEXT("backwards"), JetMath::ThrottleForSpeed(-10.0, J), 0.f, 1e-6f);
			TestEqual(TEXT("over"), JetMath::ThrottleForSpeed(200.0, J), 1.f, 1e-6f);
		});
	});

	Describe("Forces", [this]()
	{
		It("scales thrust with the square of throttle and afterburner", [this]()
		{
			TestEqual(TEXT("full"), JetMath::ThrustAccel(1.f, false, J), 19.6, 1e-5);
			TestEqual(TEXT("half"), JetMath::ThrustAccel(0.5f, false, J), 4.9, 1e-5);
			TestEqual(TEXT("full + afterburner"), JetMath::ThrustAccel(1.f, true, J), 63.504, 1e-3);
			TestEqual(TEXT("drag coefficient"), JetMath::DragCoefficient(J), 19.6 / 14400.0, 1e-8);
		});
		It("limits lift below the corner speed", [this]()
		{
			const double Max = FMath::DegreesToRadians(65.0) * 94.0; // 106.64 m/s^2
			TestEqual(TEXT("at corner"), JetMath::LiftCap(94.0, J), Max, 1e-4);
			TestEqual(TEXT("half corner"), JetMath::LiftCap(47.0, J), Max * 0.25, 1e-4);
			TestEqual(TEXT("above"), JetMath::LiftCap(188.0, J), Max, 1e-4);
			TestEqual(TEXT("at rest"), JetMath::LiftCap(0.0, J), 0.0, 1e-9);
		});
		It("stays finite at rest, flying backwards, very fast and with no nose", [this]()
		{
			const FVector G(0.0, 0.0, -9.8);
			const FVector Cases[] = { FVector::ZeroVector, FVector(-50.0, 0.0, 0.0), FVector(1.0e6, 0.0, 0.0), FVector(0.0, 0.0, -300.0) };
			for (const FVector& V : Cases)
			{
				TestFalse(*FString::Printf(TEXT("finite at %s"), *V.ToString()), JetMath::ControlAccelWorld(FVector::ForwardVector, V, G, Throttle(1.f, true), J, 1.f / 120.f).ContainsNaN());
			}
			TestFalse(TEXT("zero nose"), JetMath::ControlAccelWorld(FVector::ZeroVector, FVector(50.0, 0.0, 0.0), G, Throttle(1.f), J, 1.f / 120.f).ContainsNaN());
			ExpectNear(TEXT("parked, idle: gravity is not cancelled"), JetMath::ControlAccelWorld(FVector::ForwardVector, FVector::ZeroVector, G, Throttle(0.f), J, 1.f / 120.f), FVector::ZeroVector);
			TestTrue(TEXT("drag opposes backwards flight"), JetMath::ControlAccelWorld(FVector::ForwardVector, FVector(-50.0, 0.0, 0.0), G, Throttle(0.f), J, 1.f / 120.f).X > 0.0);
		});
		It("clamps degenerate tuning instead of dividing by zero", [this]()
		{
			J.LevelTopSpeed = 0.f;
			J.CornerSpeed = 0.f;
			J.AfterburnerMultiplier = 0.5f;
			TestTrue(TEXT("drag finite"), FMath::IsFinite(JetMath::DragCoefficient(J)));
			TestEqual(TEXT("afterburner never slows"), JetMath::ThrustAccel(1.f, true, J), JetMath::ThrustAccel(1.f, false, J), 1e-9);
			TestFalse(TEXT("accel finite"), JetMath::ControlAccelWorld(FVector::ForwardVector, FVector(30.0, 5.0, 0.0), FVector(0.0, 0.0, -9.8), Throttle(1.f), J, 1.f / 120.f).ContainsNaN());
			TestEqual(TEXT("throttle from speed"), JetMath::ThrottleForSpeed(0.5, J), 0.5f, 1e-6f);
		});
	});

	Describe("Energy (point mass)", [this]()
	{
		It("settles level flight at throttle x LevelTopSpeed and holds altitude", [this]()
		{
			const FVector V = Fly(FVector::ForwardVector, FVector(30.0, 0.0, 0.0), Throttle(0.5f), 40.f);
			TestEqual(TEXT("speed"), V.X, 60.0, 0.2);
			TestEqual(TEXT("no sink"), V.Z, 0.0, 1e-3);
		});
		It("reaches LevelTopSpeed x AfterburnerMultiplier on afterburner", [this]()
		{
			TestEqual(TEXT("speed"), Fly(FVector::ForwardVector, FVector(120.0, 0.0, 0.0), Throttle(1.f, true), 40.f).X, 216.0, 0.2);
		});
		It("loses speed climbing and gains it diving", [this]()
		{
			TestEqual(TEXT("vertical climb"), Fly(FVector::UpVector, FVector(0.0, 0.0, 120.0), Throttle(1.f), 60.f).Z, 84.85, 0.2);
			TestEqual(TEXT("climb on afterburner"), Fly(FVector::UpVector, FVector(0.0, 0.0, 120.0), Throttle(1.f, true), 60.f).Z, 198.64, 0.2);
			TestEqual(TEXT("vertical dive"), Fly(FVector::DownVector, FVector(0.0, 0.0, -120.0), Throttle(1.f), 60.f).Z, -146.97, 0.2);
		});
		It("holds altitude above ~103 km/h and sinks below it", [this]()
		{
			TestEqual(TEXT("40 m/s holds"), Fly(FVector::ForwardVector, FVector(40.0, 0.0, 0.0), Throttle(40.f / 120.f), 5.f).Z, 0.0, 1e-3);
			const FVector Slow = Fly(FVector::ForwardVector, FVector(20.0, 0.0, 0.0), Throttle(20.f / 120.f), 1.f);
			TestTrue(*FString::Printf(TEXT("20 m/s sinks: vz %.2f"), Slow.Z), Slow.Z < -3.0);
		});
		It("pulls the velocity onto the nose after a heading change", [this]()
		{
			const FVector Start = FVector(FMath::Cos(FMath::DegreesToRadians(30.0)), FMath::Sin(FMath::DegreesToRadians(30.0)), 0.0) * 60.0;
			const FVector V = Fly(FVector::ForwardVector, Start, Throttle(0.5f), 3.f);
			TestTrue(*FString::Printf(TEXT("sideslip %.3f deg"), SideslipDeg(FVector::ForwardVector, V)), SideslipDeg(FVector::ForwardVector, V) < 1.0);
		});
		It("stays finite and slows down with LevelTopSpeed at its floor", [this]()
		{
			// Floored to 1 m/s the drag coefficient is 19.6 /m: an explicit 120 Hz step overshoots above ~12 m/s.
			J.LevelTopSpeed = 0.f;
			const FVector V = Fly(FVector::ForwardVector, FVector(100.0, 0.0, 0.0), Throttle(0.f), 2.f, FVector::ZeroVector);
			TestFalse(*FString::Printf(TEXT("finite: %s"), *V.ToString()), V.ContainsNaN() || !FMath::IsFinite(V.X));
			TestTrue(*FString::Printf(TEXT("slowed, never reversed: %s"), *V.ToString()), V.X >= 0.0 && V.X < 100.0);
		});
		It("with gravity off, coasts level and only drag slows it", [this]()
		{
			const FVector V = Fly(FVector::ForwardVector, FVector(60.0, 0.0, 0.0), Throttle(0.f), 5.f, FVector::ZeroVector);
			TestEqual(TEXT("no sink"), V.Z, 0.0, 1e-9);
			TestTrue(*FString::Printf(TEXT("slowed to %.2f"), V.X), V.X < 50.0 && V.X > 0.0);
		});
		It("converts units and adds gravity in LinearAccelWorld", [this]()
		{
			// Level at 60 m/s, throttle 0.5: thrust cancels drag and lift cancels gravity.
			ExpectNear(TEXT("balanced"), JetMath::LinearAccelWorld(FQuat::Identity, FVector(6000.0, 0.0, 0.0), true, Throttle(0.5f), J, P, 1.f / 120.f), FVector::ZeroVector, 1e-2);
			// Parked at rest, idle: only gravity, in cm/s^2.
			ExpectNear(TEXT("parked"), JetMath::LinearAccelWorld(FQuat::Identity, FVector::ZeroVector, true, Throttle(0.f), J, P, 1.f / 120.f), FVector(0.0, 0.0, -980.0), 1e-2);
		});
	});

	Describe("Turn rate", [this]()
	{
		It("peaks at the corner speed and falls off on both sides", [this]()
		{
			TestEqual(TEXT("corner"), JetMath::TurnFactor(94.0, J), 1.0, 1e-9);
			TestEqual(TEXT("half corner"), JetMath::TurnFactor(47.0, J), 0.5, 1e-9);
			TestEqual(TEXT("twice corner"), JetMath::TurnFactor(188.0, J), 0.5, 1e-9);
			TestEqual(TEXT("floor when slow"), JetMath::TurnFactor(10.0, J), 0.25, 1e-9);
			TestEqual(TEXT("floor at rest"), JetMath::TurnFactor(0.0, J), 0.25, 1e-9);
			TestEqual(TEXT("floor when very fast"), JetMath::TurnFactor(1000.0, J), 0.25, 1e-9);
		});
		It("scales pitch and yaw but not roll", [this]()
		{
			ExpectNear(TEXT("at corner"), JetMath::MaxPilotRates(94.0, J), FVector(140.0, 65.0, 40.0));
			ExpectNear(TEXT("half corner"), JetMath::MaxPilotRates(47.0, J), FVector(140.0, 32.5, 20.0));
		});
		It("clamps MinTurnFactor to 1 and survives a zero corner speed", [this]()
		{
			J.MinTurnFactor = 5.f;
			TestEqual(TEXT("floor clamped"), JetMath::TurnFactor(10.0, J), 1.0, 1e-9);
			J.CornerSpeed = 0.f;
			TestTrue(TEXT("finite"), FMath::IsFinite(JetMath::TurnFactor(30.0, J)));
		});
		It("tracks full pitch at the corner speed and half of it at twice the speed", [this]()
		{
			FJetCommand Cmd;
			Cmd.Pitch = 1.f;
			FQuat Q = FQuat::Identity;
			FVector W = Spin(Q, FVector::ZeroVector, 94.0, Cmd, 1.5f);
			TestEqual(TEXT("pitch rate at corner"), FlightMath::AngVelToPilotRates(Q.UnrotateVector(W)).Y, 65.0, 1.0);
			Q = FQuat::Identity;
			W = Spin(Q, FVector::ZeroVector, 188.0, Cmd, 1.5f);
			TestEqual(TEXT("pitch rate at twice corner"), FlightMath::AngVelToPilotRates(Q.UnrotateVector(W)).Y, 32.5, 1.0);
		});
		It("rolls at RollRate whatever the speed", [this]()
		{
			FJetCommand Cmd;
			Cmd.Roll = 1.f;
			FQuat Q = FQuat::Identity;
			const FVector W = Spin(Q, FVector::ZeroVector, 188.0, Cmd, 1.5f);
			TestEqual(TEXT("roll rate"), FlightMath::AngVelToPilotRates(Q.UnrotateVector(W)).X, 140.0, 1.0);
		});
		It("maps nose up, roll and yaw right to the pilot convention", [this]()
		{
			FJetCommand Cmd;
			Cmd.Pitch = 1.f;
			Cmd.Roll = -1.f;
			Cmd.Yaw = 0.5f;
			ExpectNear(TEXT("targets"), JetMath::TargetPilotRates(Cmd, FQuat::Identity, 94.0, J), FVector(-140.0, 65.0, 20.0));
		});
	});

	Describe("Auto-level", [this]()
	{
		It("keeps yaw with the player and commands nothing when level", [this]()
		{
			FJetCommand Cmd;
			Cmd.bAutoLevel = true;
			Cmd.Yaw = 1.f;
			Cmd.Pitch = 1.f;
			ExpectNear(TEXT("level"), JetMath::TargetPilotRates(Cmd, FQuat::Identity, 94.0, J), FVector(0.0, 0.0, 40.0));
		});
		It("pitches a raised nose down and rolls a right bank left, within the rate limits", [this]()
		{
			FJetCommand Cmd;
			Cmd.bAutoLevel = true;
			ExpectNear(TEXT("nose up 10"), JetMath::TargetPilotRates(Cmd, FQuat(FRotator(10.0, 0.0, 0.0)), 94.0, J), FVector(0.0, -25.0, 0.0));
			ExpectNear(TEXT("right bank 90"), JetMath::TargetPilotRates(Cmd, RollRight(90.0), 94.0, J), FVector(-140.0, 0.0, 0.0));
		});
		It("levels from any attitude", [this]()
		{
			const TArray<FQuat> Starts = {
				FQuat(FRotator(30.0, 0.0, 0.0)),
				FQuat(FRotator(30.0, 0.0, 0.0)) * RollRight(40.0),
				RollRight(170.0),
				RollRight(180.0),
				FQuat(FRotator(80.0, 0.0, 0.0)),
				FQuat(FRotator(-60.0, 0.0, 0.0)) * RollRight(120.0),
				FQuat(FRotator(0.0, 45.0, 0.0)) * RollRight(-100.0),
			};
			FJetCommand Cmd;
			Cmd.bAutoLevel = true;
			for (int32 Index = 0; Index < Starts.Num(); ++Index)
			{
				FQuat Q = Starts[Index];
				const FVector W = Spin(Q, FVector::ZeroVector, 94.0, Cmd, 8.f);
				const double Tilt = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Q.GetUpVector().Z, -1.0, 1.0)));
				TestTrue(*FString::Printf(TEXT("start %d tilt %.3f deg"), Index, Tilt), Tilt < 1.0);
				TestTrue(*FString::Printf(TEXT("start %d settled"), Index), FMath::RadiansToDegrees(W.Size()) < 1.0);
			}
		});
		It("keeps the heading while leveling a pure roll", [this]()
		{
			FQuat Q = FQuat(FRotator(0.0, 30.0, 0.0)) * RollRight(60.0);
			FJetCommand Cmd;
			Cmd.bAutoLevel = true;
			Spin(Q, FVector::ZeroVector, 94.0, Cmd, 6.f);
			const FVector Forward = Q.GetForwardVector();
			TestEqual(TEXT("heading"), FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)), 30.0, 1.0);
		});
	});

	Describe("Camera", [this]()
	{
		It("engages stick look past the threshold", [this]()
		{
			TestFalse(TEXT("noise"), JetMath::IsStickLooking(FVector2D(0.03, 0.03), J));
			TestTrue(TEXT("push"), JetMath::IsStickLooking(FVector2D(0.1, 0.0), J));
		});
		It("turns the view with mouse and stick, up is +Y, within the limits", [this]()
		{
			ExpectNear(TEXT("mouse"), JetMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D(10.0, 5.0), FVector2D::ZeroVector, true, 0.016f, J), FVector2D(66.0, 33.0));
			ExpectNear(TEXT("stick one second"), JetMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D(0.5, -0.25), true, 1.f, J), FVector2D(70.0, -35.0));
			ExpectNear(TEXT("limits"), JetMath::UpdateFreeLook(FVector2D(160.0, 75.0), FVector2D(100.0, 100.0), FVector2D::ZeroVector, true, 0.016f, J), FVector2D(170.0, 80.0));
			J.bInvertFreeLookPitch = true;
			ExpectNear(TEXT("inverted"), JetMath::UpdateFreeLook(FVector2D::ZeroVector, FVector2D(0.0, 5.0), FVector2D::ZeroVector, true, 0.016f, J), FVector2D(0.0, -33.0));
		});
		It("eases back to centre when released, without overshoot on a long frame", [this]()
		{
			ExpectNear(TEXT("half way"), JetMath::UpdateFreeLook(FVector2D(40.0, -20.0), FVector2D::ZeroVector, FVector2D::ZeroVector, false, 1.f / 16.f, J), FVector2D(20.0, -10.0));
			ExpectNear(TEXT("long frame"), JetMath::UpdateFreeLook(FVector2D(40.0, -20.0), FVector2D::ZeroVector, FVector2D::ZeroVector, false, 10.f, J), FVector2D::ZeroVector);
		});
		It("composes free look on the arm's mesh yaw", [this]()
		{
			const FRotator R = JetMath::ArmRotation(FVector2D(-20.0, 10.0), 90.f);
			TestEqual(TEXT("pitch"), R.Pitch, 10.0, 1e-6);
			TestEqual(TEXT("yaw"), R.Yaw, 70.0, 1e-6);
			TestEqual(TEXT("roll"), R.Roll, 0.0, 1e-6);
		});
		It("eases the FOV toward base plus the afterburner bonus", [this]()
		{
			TestEqual(TEXT("afterburner, long frame"), JetMath::UpdateFOV(90.f, true, 10.f, J), 104.f, 1e-4f);
			TestEqual(TEXT("back to base"), JetMath::UpdateFOV(104.f, false, 10.f, J), 90.f, 1e-4f);
			TestEqual(TEXT("an eighth of a second"), JetMath::UpdateFOV(90.f, true, 0.125f, J), 97.f, 1e-4f);
			J.BaseFOV = 500.f;
			TestEqual(TEXT("clamped"), JetMath::UpdateFOV(90.f, false, 10.f, J), 170.f, 1e-4f);
		});
	});
}

#endif
