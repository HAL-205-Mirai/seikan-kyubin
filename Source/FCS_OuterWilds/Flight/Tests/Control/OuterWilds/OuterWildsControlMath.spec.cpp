#include "Misc/AutomationTest.h"
#include "Flight/Control/FlightMath.h"
#include "Flight/Control/OuterWilds/OuterWildsControlMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOuterWildsControlMathSpec, "FCS.Flight.Control.OuterWilds.OuterWildsControlMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipFlightParams P;

	void ExpectNear(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected, double Tolerance = 1e-4)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	void ExpectNear(const TCHAR* What, const FVector& Actual, const FVector& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	/** Semi-implicit Euler like the physics engine, rotation driven purely by AngularAccelWorld. */
	FVector Simulate(FQuat& MeshWorld, FVector AngVelWorld, const FShipInput& In, float Dt, float Seconds)
	{
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const FQuat ControlWorld = FlightMath::ControlToWorld(MeshWorld, P);
			AngVelWorld += OuterWildsMath::AngularAccelWorld(ControlWorld, AngVelWorld, In, P) * Dt;
			MeshWorld = FlightMath::IntegrateRotation(MeshWorld, AngVelWorld, Dt);
		}
		return AngVelWorld;
	}

	FQuat MeshFor(const FQuat& ControlWorld) const
	{
		return ControlWorld * FlightMath::MeshFromControl(P).Inverse();
	}

	static double TiltDeg(const FQuat& ControlWorld)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(ControlWorld.GetUpVector().Z, -1.0, 1.0)));
	}

	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

END_DEFINE_SPEC(FOuterWildsControlMathSpec)

void FOuterWildsControlMathSpec::Define()
{
	BeforeEach([this]() { P = FShipFlightParams(); });

	Describe("ShapeInput", [this]()
	{
		It("turns a keyboard diagonal into a unit-length vector", [this]()
		{
			FShipRawInput Raw;
			Raw.Translate = FVector2D(1.0, 1.0);
			ExpectNear(TEXT("W+D"), OuterWildsMath::ShapeInput(Raw, P).Translate, FVector2D(0.707107, 0.707107));
		});
		It("cancels opposite triggers and clamps cumulative roll", [this]()
		{
			FShipRawInput Raw;
			Raw.ThrustUp = 1.f;
			Raw.ThrustDown = 1.f;
			Raw.Roll = 2.f;
			const FShipInput In = OuterWildsMath::ShapeInput(Raw, P);
			TestEqual(TEXT("vertical"), In.Vertical, 0.f, 1e-5f);
			TestEqual(TEXT("roll"), In.Roll, 1.f, 1e-5f);
		});
		It("lets the mouse override a stick inside its deadzone and passes auto-level", [this]()
		{
			FShipRawInput Raw;
			Raw.Look = FVector2D(0.1, 0.0);
			Raw.LookMouse = FVector2D(2.0, 0.0);
			Raw.ThrustUp = 0.525f;
			Raw.bAutoLevel = true;
			const FShipInput In = OuterWildsMath::ShapeInput(Raw, P);
			ExpectNear(TEXT("look"), In.Look, FVector2D(2.0 * P.MouseSensitivity, 0.0));
			TestEqual(TEXT("vertical"), In.Vertical, 0.5f, 1e-5f);
			TestTrue(TEXT("auto-level"), In.bAutoLevel);
		});
	});

	Describe("Translation", [this]()
	{
		It("uses the per-direction accelerations", [this]()
		{
			FShipInput In;
			In.Translate = FVector2D(0.0, 1.0);
			ExpectNear(TEXT("forward"), OuterWildsMath::ThrustAccelControl(In, P), FVector(20.0, 0.0, 0.0));
			P.BackAccel = 10.f;
			In.Translate = FVector2D(0.0, -0.5);
			ExpectNear(TEXT("back"), OuterWildsMath::ThrustAccelControl(In, P), FVector(-5.0, 0.0, 0.0));
			In.Translate = FVector2D(1.0, 0.0);
			ExpectNear(TEXT("right"), OuterWildsMath::ThrustAccelControl(In, P), FVector(0.0, 20.0, 0.0));
			In.Translate = FVector2D::ZeroVector;
			In.Vertical = 1.f;
			ExpectNear(TEXT("up"), OuterWildsMath::ThrustAccelControl(In, P), FVector(0.0, 0.0, 20.0));
			P.DownAccel = 12.f;
			In.Vertical = -0.5f;
			ExpectNear(TEXT("down"), OuterWildsMath::ThrustAccelControl(In, P), FVector(0.0, 0.0, -6.0));
		});
		It("adds gravity and converts to cm/s^2 in world space", [this]()
		{
			FShipInput In;
			In.Translate = FVector2D(0.0, 1.0);
			ExpectNear(TEXT("level"), OuterWildsMath::LinearAccelWorld(FQuat::Identity, FVector::ZeroVector, In, P), FVector(2000.0, 0.0, -980.0), 1e-2);
			ExpectNear(TEXT("facing +Y"), OuterWildsMath::LinearAccelWorld(FQuat(FRotator(0.0, 90.0, 0.0)), FVector::ZeroVector, In, P), FVector(0.0, 2000.0, -980.0), 1e-2);
		});
		It("drops gravity in zero-g", [this]()
		{
			FShipInput In;
			In.bGravity = false;
			ExpectNear(TEXT("no input"), OuterWildsMath::LinearAccelWorld(FQuat::Identity, FVector::ZeroVector, In, P), FVector::ZeroVector, 1e-6);
			In.Vertical = 1.f;
			ExpectNear(TEXT("full up"), OuterWildsMath::LinearAccelWorld(FQuat::Identity, FVector::ZeroVector, In, P), FVector(0.0, 0.0, 2000.0), 1e-2);
		});
		It("hovers at 0.49 up-thrust", [this]()
		{
			FShipInput In;
			In.Vertical = 0.49f;
			TestEqual(TEXT("net z"), OuterWildsMath::LinearAccelWorld(FQuat::Identity, FVector::ZeroVector, In, P).Z, 0.0, 1e-2);
		});
	});

	Describe("TargetPilotRates", [this]()
	{
		It("maps stick and roll to the max rates", [this]()
		{
			FShipInput In;
			In.Look = FVector2D(0.5, 1.0);
			In.Roll = -1.f;
			ExpectNear(TEXT("rates"), OuterWildsMath::TargetPilotRates(In, FQuat::Identity, P), FVector(-90.0, 60.0, 30.0));
			P.bInvertPitch = true;
			TestEqual(TEXT("inverted pitch"), OuterWildsMath::TargetPilotRates(In, FQuat::Identity, P).Y, -60.0, 1e-3);
		});
		It("auto-level keeps yaw input and commands nothing when level", [this]()
		{
			FShipInput In;
			In.Look = FVector2D(1.0, 1.0);
			In.bAutoLevel = true;
			ExpectNear(TEXT("level"), OuterWildsMath::TargetPilotRates(In, FQuat::Identity, P), FVector(0.0, 0.0, 60.0));
		});
		It("auto-level pitches a raised nose down and rolls a right bank left", [this]()
		{
			FShipInput In;
			In.bAutoLevel = true;
			TestTrue(TEXT("pitch down"), OuterWildsMath::TargetPilotRates(In, FQuat(FRotator(30.0, 0.0, 0.0)), P).Y < 0.0);
			TestTrue(TEXT("roll left"), OuterWildsMath::TargetPilotRates(In, RollRight(40.0), P).X < 0.0);
		});
	});

	Describe("RateControl", [this]()
	{
		It("is proportional below the cap and saturates above it", [this]()
		{
			ExpectNear(TEXT("proportional"), OuterWildsMath::RateControl(FVector::ZeroVector, FVector(10.0, 0.0, 0.0), P), FVector(80.0, 0.0, 0.0));
			ExpectNear(TEXT("saturated"), OuterWildsMath::RateControl(FVector::ZeroVector, FVector(100.0, -100.0, 0.0), P), FVector(180.0, -180.0, 0.0));
		});
		It("uses the mode's RateGain and MaxAngularAccel", [this]()
		{
			ExpectNear(TEXT("agrees with FlightMath"),
				OuterWildsMath::RateControl(FVector(1.0, 2.0, 3.0), FVector(10.0, 0.0, -50.0), P),
				FlightMath::RateControl(FVector(1.0, 2.0, 3.0), FVector(10.0, 0.0, -50.0), P.RateGain, P.MaxAngularAccel));
		});
		It("gives zero acceleration with zero gains", [this]()
		{
			P.RateGain = 0.f;
			P.LevelGain = 0.f;
			FShipInput In;
			In.bAutoLevel = true;
			const FVector Alpha = OuterWildsMath::AngularAccelWorld(RollRight(90.0), FVector(0.1, 0.2, 0.3), In, P);
			TestFalse(TEXT("not NaN"), Alpha.ContainsNaN());
			ExpectNear(TEXT("zero"), Alpha, FVector::ZeroVector);
		});
	});

	Describe("Brake", [this]()
	{
		It("cuts the player's input and levels while the brake is held", [this]()
		{
			FShipRawInput Raw;
			Raw.Translate = FVector2D(1.0, 1.0);
			Raw.Look = FVector2D(0.8, -0.5);
			Raw.LookMouse = FVector2D(10.0, 0.0);
			Raw.ThrustUp = 1.f;
			Raw.Roll = 1.f;
			Raw.bBrake = true;
			const FShipInput In = OuterWildsMath::ShapeInput(Raw, P);
			TestTrue(TEXT("braking"), In.bBrake);
			TestTrue(TEXT("auto-level"), In.bAutoLevel);
			ExpectNear(TEXT("no translation"), In.Translate, FVector2D::ZeroVector);
			ExpectNear(TEXT("no look"), In.Look, FVector2D::ZeroVector);
			TestEqual(TEXT("no vertical thrust"), In.Vertical, 0.f);
			TestEqual(TEXT("no roll"), In.Roll, 0.f);
			TestFalse(TEXT("off without the key"), OuterWildsMath::ShapeInput(FShipRawInput(), P).bBrake);
		});
		It("pushes against the velocity with the brake's own thrust, up to BrakeAccel", [this]()
		{
			ExpectNear(TEXT("fast: capped"), OuterWildsMath::BrakeAccelWorld(FQuat::Identity, FVector(100.0, 0.0, 0.0), false, P), FVector(-P.BrakeAccel, 0.0, 0.0));
			TestTrue(TEXT("stronger than the manual thrusters"), P.BrakeAccel > P.BackAccel);
			ExpectNear(TEXT("slow: proportional"), OuterWildsMath::BrakeAccelWorld(FQuat::Identity, FVector(0.0, 2.0, -1.0), false, P),
				FVector(0.0, -2.0 * P.BrakeGain, 1.0 * P.BrakeGain));
			ExpectNear(TEXT("at rest in zero-g: nothing"), OuterWildsMath::BrakeAccelWorld(FQuat::Identity, FVector::ZeroVector, false, P), FVector::ZeroVector);
		});
		It("carries the weight on the bottom thrusters, along the ship's up", [this]()
		{
			ExpectNear(TEXT("level"), OuterWildsMath::BrakeAccelWorld(FQuat::Identity, FVector::ZeroVector, true, P), FVector(0.0, 0.0, P.Gravity));
			const FVector Tilted = OuterWildsMath::BrakeAccelWorld(RollRight(30.0), FVector::ZeroVector, true, P);
			TestEqual(TEXT("tilted: holds the weight"), Tilted.Z, static_cast<double>(P.Gravity), 1e-3);
			TestTrue(TEXT("tilted: along the ship's up"), Tilted.GetSafeNormal().Equals(RollRight(30.0).GetUpVector(), 1e-4));
			ExpectNear(TEXT("inverted: never pushes down"), OuterWildsMath::BrakeAccelWorld(RollRight(180.0), FVector::ZeroVector, true, P), FVector::ZeroVector);
			P.UpAccel = 5.f;
			TestEqual(TEXT("no more than UpAccel"), OuterWildsMath::BrakeAccelWorld(FQuat::Identity, FVector::ZeroVector, true, P).Z, 5.0, 1e-4);
		});
		It("stops a moving ship and hovers where it stopped, whatever the stick says", [this]()
		{
			FShipRawInput Raw;
			Raw.Translate = FVector2D(0.0, 1.0);
			Raw.ThrustDown = 1.f;
			Raw.bBrake = true;
			const FShipInput In = OuterWildsMath::ShapeInput(Raw, P);
			FVector Velocity(6000.0, -1500.0, -500.0); // cm/s
			FVector Position = FVector::ZeroVector;
			const float Dt = 1.f / 120.f;
			for (int32 Step = 0; Step < 6 * 120; ++Step)
			{
				Velocity += OuterWildsMath::LinearAccelWorld(FQuat::Identity, Velocity, In, P) * Dt;
				Position += Velocity * Dt;
			}
			TestTrue(*FString::Printf(TEXT("stopped: %s cm/s"), *Velocity.ToString()), Velocity.Size() < 1.0);
			const FVector Stopped = Position;
			for (int32 Step = 0; Step < 2 * 120; ++Step)
			{
				Velocity += OuterWildsMath::LinearAccelWorld(FQuat::Identity, Velocity, In, P) * Dt;
				Position += Velocity * Dt;
			}
			TestTrue(*FString::Printf(TEXT("hovers: moved %.3f cm"), (Position - Stopped).Size()), (Position - Stopped).Size() < 1.0);
		});
		It("reads a thrust back as the input that gives it, for the gauge", [this]()
		{
			FShipInput In;
			In.Translate = FVector2D(-0.25, 0.5);
			In.Vertical = 1.f;
			ExpectNear(TEXT("round trip"), OuterWildsMath::ThrustInputForAccel(OuterWildsMath::ThrustAccelControl(In, P), P), FVector(0.5, -0.25, 1.0));
			ExpectNear(TEXT("past the thrusters: clamped"), OuterWildsMath::ThrustInputForAccel(FVector(-40.0, 0.0, -30.0), P), FVector(-1.0, 0.0, -1.0));
			P.BackAccel = 10.f;
			ExpectNear(TEXT("per direction"), OuterWildsMath::ThrustInputForAccel(FVector(-5.0, 0.0, 0.0), P), FVector(-0.5, 0.0, 0.0));
		});
	});

	Describe("Closed loop", [this]()
	{
		It("stops a spin with no input", [this]()
		{
			FQuat Mesh = MeshFor(FQuat::Identity);
			const FVector AngVel = Simulate(Mesh, FlightMath::PilotRatesToAngVel(FVector(0.0, 0.0, 60.0)), FShipInput(), 1.f / 120.f, 2.f);
			TestTrue(*FString::Printf(TEXT("rate %s"), *FlightMath::AngVelToPilotRates(AngVel).ToString()), FlightMath::AngVelToPilotRates(AngVel).Size() < 0.5);
		});
		It("tracks full yaw stick", [this]()
		{
			FQuat Mesh = MeshFor(FQuat::Identity);
			FShipInput In;
			In.Look = FVector2D(1.0, 0.0);
			const FVector AngVel = Simulate(Mesh, FVector::ZeroVector, In, 1.f / 120.f, 1.5f);
			const FVector Pilot = FlightMath::AngVelToPilotRates(FlightMath::ControlToWorld(Mesh, P).UnrotateVector(AngVel));
			TestEqual(TEXT("yaw rate"), Pilot.Z, 60.0, 1.0);
		});
		It("does not overshoot at 20 Hz", [this]()
		{
			FVector AngVel = FlightMath::PilotRatesToAngVel(FVector(0.0, 0.0, 60.0));
			double Previous = 60.0;
			bool bMonotonic = true;
			for (int32 Step = 0; Step < 60; ++Step)
			{
				AngVel += OuterWildsMath::AngularAccelWorld(FQuat::Identity, AngVel, FShipInput(), P) * 0.05;
				const double Yaw = FlightMath::AngVelToPilotRates(AngVel).Z;
				bMonotonic &= Yaw >= -1e-6 && Yaw <= Previous + 1e-6;
				Previous = Yaw;
			}
			TestTrue(TEXT("monotonic, no sign change"), bMonotonic);
			TestTrue(*FString::Printf(TEXT("final %.3f"), Previous), Previous < 1.0);
		});
		It("stays bounded with a huge gain", [this]()
		{
			P.RateGain = 1.0e6f;
			FQuat Mesh = MeshFor(FQuat::Identity);
			const FVector AngVel = Simulate(Mesh, FlightMath::PilotRatesToAngVel(FVector(0.0, 0.0, 60.0)), FShipInput(), 1.f / 120.f, 2.f);
			TestFalse(TEXT("not NaN"), AngVel.ContainsNaN());
			TestTrue(TEXT("chatter within one step of the cap"), FlightMath::AngVelToPilotRates(AngVel).Size() <= 1.51);
		});
		It("auto-levels from any attitude", [this]()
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
			FShipInput In;
			In.bAutoLevel = true;
			for (int32 Index = 0; Index < Starts.Num(); ++Index)
			{
				FQuat Mesh = MeshFor(Starts[Index]);
				const FVector AngVel = Simulate(Mesh, FVector::ZeroVector, In, 1.f / 120.f, 8.f);
				const double Tilt = TiltDeg(FlightMath::ControlToWorld(Mesh, P));
				TestTrue(*FString::Printf(TEXT("start %d tilt %.3f deg"), Index, Tilt), Tilt < 1.0);
				TestTrue(*FString::Printf(TEXT("start %d settled"), Index), FMath::RadiansToDegrees(AngVel.Size()) < 1.0);
			}
		});
		It("keeps the heading while leveling a pure roll", [this]()
		{
			FQuat Mesh = MeshFor(FQuat(FRotator(0.0, 30.0, 0.0)) * RollRight(60.0));
			FShipInput In;
			In.bAutoLevel = true;
			Simulate(Mesh, FVector::ZeroVector, In, 1.f / 120.f, 6.f);
			const FVector Forward = FlightMath::ControlToWorld(Mesh, P).GetForwardVector();
			TestEqual(TEXT("heading"), FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)), 30.0, 1.0);
		});
	});
}

#endif
