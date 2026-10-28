#include "Misc/AutomationTest.h"
#include "FlightCoreMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightCoreMathSpec, "FlightControl.Core.FlightCoreMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;

	void ExpectNear(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected, double Tolerance = 1e-4)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	void ExpectNear(const TCHAR* What, const FVector& Actual, const FVector& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

END_DEFINE_SPEC(FFlightCoreMathSpec)

void FFlightCoreMathSpec::Define()
{
	BeforeEach([this]() { P = FFlightBodyParams(); });

	Describe("ShapeStick", [this]()
	{
		It("returns zero inside the deadzone", [this]()
		{
			ExpectNear(TEXT("inside"), FlightCoreMath::ShapeStick(FVector2D(0.1, 0.05), 0.15f, 1.5f), FVector2D::ZeroVector);
		});
		It("keeps full deflection at magnitude 1", [this]()
		{
			ExpectNear(TEXT("right"), FlightCoreMath::ShapeStick(FVector2D(1.0, 0.0), 0.15f, 1.5f), FVector2D(1.0, 0.0));
			ExpectNear(TEXT("back"), FlightCoreMath::ShapeStick(FVector2D(0.0, -1.0), 0.15f, 1.5f), FVector2D(0.0, -1.0));
		});
		It("rescales past the deadzone and applies the curve", [this]()
		{
			// (0.575 - 0.15) / 0.85 = 0.5 -> 0.5^1.5 = 0.353553
			ExpectNear(TEXT("half"), FlightCoreMath::ShapeStick(FVector2D(0.575, 0.0), 0.15f, 1.5f), FVector2D(0.353553, 0.0));
		});
		It("preserves direction", [this]()
		{
			// |(0.3, 0.4)| = 0.5 -> 0.411765^1.5 = 0.264226 along (0.6, 0.8)
			ExpectNear(TEXT("dir"), FlightCoreMath::ShapeStick(FVector2D(0.3, 0.4), 0.15f, 1.5f), FVector2D(0.158536, 0.211381));
		});
		It("clamps diagonals to the unit circle", [this]()
		{
			ExpectNear(TEXT("diag"), FlightCoreMath::ShapeStick(FVector2D(1.0, 1.0), 0.15f, 1.5f), FVector2D(0.707107, 0.707107));
		});
		It("stays finite for extreme tuning values", [this]()
		{
			const FVector2D Shaped = FlightCoreMath::ShapeStick(FVector2D(1.0, 0.0), 1.0f, 0.0f);
			TestFalse(TEXT("not NaN"), Shaped.ContainsNaN());
			ExpectNear(TEXT("deadzone clamps below 1"), Shaped, FVector2D(1.0, 0.0));
		});
	});

	Describe("ShapeAxis", [this]()
	{
		It("shapes one stick axis with the deadzone and curve, keeping the sign", [this]()
		{
			TestEqual(TEXT("inside deadzone"), FlightCoreMath::ShapeAxis(0.1f, 0.15f, 1.5f), 0.f, 1e-6f);
			TestEqual(TEXT("half"), FlightCoreMath::ShapeAxis(0.575f, 0.15f, 1.5f), 0.353553f, 1e-5f);
			TestEqual(TEXT("negative half"), FlightCoreMath::ShapeAxis(-0.575f, 0.15f, 1.5f), -0.353553f, 1e-5f);
			TestEqual(TEXT("full"), FlightCoreMath::ShapeAxis(-1.f, 0.15f, 1.5f), -1.f, 1e-6f);
		});
	});

	Describe("ShapeTrigger / MouseToStick / CombineLook", [this]()
	{
		It("applies the trigger deadzone and rescales", [this]()
		{
			TestEqual(TEXT("inside"), FlightCoreMath::ShapeTrigger(0.04f, 0.05f), 0.f, 1e-5f);
			TestEqual(TEXT("half"), FlightCoreMath::ShapeTrigger(0.525f, 0.05f), 0.5f, 1e-5f);
			TestEqual(TEXT("full"), FlightCoreMath::ShapeTrigger(1.f, 0.05f), 1.f, 1e-5f);
			TestEqual(TEXT("over"), FlightCoreMath::ShapeTrigger(1.2f, 0.05f), 1.f, 1e-5f);
			TestEqual(TEXT("negative"), FlightCoreMath::ShapeTrigger(-0.3f, 0.05f), 0.f, 1e-5f);
		});
		It("scales and clamps mouse delta", [this]()
		{
			ExpectNear(TEXT("mouse"), FlightCoreMath::MouseToStick(FVector2D(10.0, -40.0), 0.05f), FVector2D(0.5, -1.0));
		});
		It("takes the larger magnitude per axis", [this]()
		{
			ExpectNear(TEXT("combine"), FlightCoreMath::CombineLook(FVector2D(0.3, -0.8), FVector2D(-0.5, 0.2)), FVector2D(-0.5, -0.8));
		});
	});

	Describe("Control frame", [this]()
	{
		It("maps control forward/right/up to mesh +Y/-X/+Z", [this]()
		{
			P.MeshYawOffsetDeg = 90.f;
			const FQuat Q = FlightCoreMath::MeshFromControl(P);
			ExpectNear(TEXT("forward"), Q.RotateVector(FVector::ForwardVector), FVector(0.0, 1.0, 0.0));
			ExpectNear(TEXT("right"), Q.RotateVector(FVector::RightVector), FVector(-1.0, 0.0, 0.0));
			ExpectNear(TEXT("up"), Q.RotateVector(FVector::UpVector), FVector(0.0, 0.0, 1.0));
		});
		It("follows MeshYawOffsetDeg", [this]()
		{
			P.MeshYawOffsetDeg = -90.f;
			ExpectNear(TEXT("forward"), FlightCoreMath::MeshFromControl(P).RotateVector(FVector::ForwardVector), FVector(0.0, -1.0, 0.0));
		});
		It("composes the mesh world rotation", [this]()
		{
			P.MeshYawOffsetDeg = 90.f;
			const FQuat Control = FlightCoreMath::ControlToWorld(FQuat(FRotator(0.0, -90.0, 0.0)), P);
			ExpectNear(TEXT("forward"), Control.GetForwardVector(), FVector(1.0, 0.0, 0.0));
		});
		It("gives the level right of the heading, and the body's right flattened straight up or down", [this]()
		{
			ExpectNear(TEXT("level"), FlightCoreMath::LevelRight(FQuat::Identity), FVector(0.0, 1.0, 0.0));
			ExpectNear(TEXT("heading +Y, pitched"), FlightCoreMath::LevelRight(FQuat(FRotator(30.0, 90.0, 0.0))), FVector(-1.0, 0.0, 0.0));
			ExpectNear(TEXT("and banked"), FlightCoreMath::LevelRight(FQuat(FRotator(30.0, 90.0, 0.0)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-40.0))), FVector(-1.0, 0.0, 0.0));
			ExpectNear(TEXT("straight up"), FlightCoreMath::LevelRight(FQuat(FRotator(90.0, 0.0, 0.0))), FVector(0.0, 1.0, 0.0));
			ExpectNear(TEXT("straight up, inverted"), FlightCoreMath::LevelRight(FQuat(FRotator(90.0, 0.0, 0.0)) * FQuat(FVector::ForwardVector, UE_PI)), FVector(0.0, -1.0, 0.0));
		});
	});

	Describe("Attitude and pilot rates", [this]()
	{
		It("measures pitch and roll", [this]()
		{
			float Pitch = 0.f, Roll = 0.f;
			FlightCoreMath::PitchRollDeg(FQuat::Identity, Pitch, Roll);
			TestEqual(TEXT("level pitch"), Pitch, 0.f, 1e-3f);
			TestEqual(TEXT("level roll"), Roll, 0.f, 1e-3f);
			FlightCoreMath::PitchRollDeg(FQuat(FRotator(30.0, 0.0, 0.0)), Pitch, Roll);
			TestEqual(TEXT("nose up"), Pitch, 30.f, 1e-3f);
			FlightCoreMath::PitchRollDeg(RollRight(40.0), Pitch, Roll);
			TestEqual(TEXT("right wing down"), Roll, 40.f, 1e-3f);
		});
		It("pitch up raises the nose, yaw right turns right, roll right lowers the right wing", [this]()
		{
			const FQuat PitchUp = FlightCoreMath::IntegrateRotation(FQuat::Identity, FlightCoreMath::PilotRatesToAngVel(FVector(0.0, 30.0, 0.0)), 0.5f);
			TestTrue(TEXT("nose up"), PitchUp.GetForwardVector().Z > 0.25);
			const FQuat YawRight = FlightCoreMath::IntegrateRotation(FQuat::Identity, FlightCoreMath::PilotRatesToAngVel(FVector(0.0, 0.0, 30.0)), 0.5f);
			TestTrue(TEXT("turns right"), YawRight.GetForwardVector().Y > 0.25);
			const FQuat RollR = FlightCoreMath::IntegrateRotation(FQuat::Identity, FlightCoreMath::PilotRatesToAngVel(FVector(30.0, 0.0, 0.0)), 0.5f);
			TestTrue(TEXT("right wing down"), RollR.GetRightVector().Z < -0.25);
		});
		It("round-trips pilot rates", [this]()
		{
			ExpectNear(TEXT("round trip"), FlightCoreMath::AngVelToPilotRates(FlightCoreMath::PilotRatesToAngVel(FVector(10.0, -20.0, 30.0))), FVector(10.0, -20.0, 30.0));
		});
		It("integrates a quarter turn", [this]()
		{
			FQuat Q = FQuat::Identity;
			for (int32 Step = 0; Step < 120; ++Step)
			{
				Q = FlightCoreMath::IntegrateRotation(Q, FVector(0.0, 0.0, UE_PI / 2.0), 1.f / 120.f);
			}
			ExpectNear(TEXT("forward"), Q.GetForwardVector(), FVector(0.0, 1.0, 0.0));
		});
	});

	Describe("RateControl", [this]()
	{
		It("is proportional to the rate error below the cap and saturates above it", [this]()
		{
			ExpectNear(TEXT("proportional"), FlightCoreMath::RateControl(FVector::ZeroVector, FVector(1.0, -2.0, 3.0), 5.f, 720.f), FVector(5.0, -10.0, 15.0));
			ExpectNear(TEXT("capped"), FlightCoreMath::RateControl(FVector::ZeroVector, FVector(200.0, -200.0, 0.0), 5.f, 720.f), FVector(720.0, -720.0, 0.0));
		});
	});

	Describe("TorqueForAngularAccel", [this]()
	{
		It("scales by principal inertia in the inertia frame", [this]()
		{
			ExpectNear(TEXT("identity"), FlightCoreMath::TorqueForAngularAccel(FQuat::Identity, FVector(2.0, 4.0, 8.0), FVector(1.0, 1.0, 1.0)), FVector(2.0, 4.0, 8.0));
			ExpectNear(TEXT("rotated"), FlightCoreMath::TorqueForAngularAccel(FQuat(FRotator(0.0, 90.0, 0.0)), FVector(2.0, 4.0, 8.0), FVector(1.0, 0.0, 0.0)), FVector(4.0, 0.0, 0.0));
		});
	});
}

#endif
