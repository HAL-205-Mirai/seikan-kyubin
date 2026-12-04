#include "Misc/AutomationTest.h"
#include "FlightControlMath.h"
#include "FlightControlParams.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightSpeedHoldSpec, "FlightControl.Core.SpeedHold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;
	FFlightDriftState Drift;

	static constexpr float Dt = 1.f / 120.f;

	static FFlightCommand Hold(float SpeedMs, float RateMs2, float Thrust = 0.f, bool bHandbrake = false)
	{
		FFlightCommand Out;
		Out.Thrust = Thrust;
		Out.bHandbrake = bHandbrake;
		Out.bSpeedHold = true;
		Out.SpeedHoldMs = SpeedMs;
		Out.SpeedHoldRateMs2 = RateMs2;
		return Out;
	}

	static FFlightCommand Plain(float Thrust = 0.f, bool bHandbrake = false)
	{
		FFlightCommand Out;
		Out.Thrust = Thrust;
		Out.bHandbrake = bHandbrake;
		return Out;
	}

	/** One 120 Hz step with the nose at +X. */
	FVector Step(const FVector& VelocityMs, const FFlightCommand& Command)
	{
		return FlightControlMath::NextVelocityMs(Drift, VelocityMs, FVector::ForwardVector, Command, C, Dt);
	}

	/** The angle between the velocity and the nose, deg; 0 at rest. */
	static double SlipDeg(const FVector& VelocityMs)
	{
		const double Speed = VelocityMs.Size();
		if (Speed < 1e-4)
		{
			return 0.0;
		}
		const double Cos = FMath::Clamp(FVector::DotProduct(VelocityMs, FVector::ForwardVector) / Speed, -1.0, 1.0);
		return FMath::RadiansToDegrees(FMath::Acos(Cos));
	}

END_DEFINE_SPEC(FFlightSpeedHoldSpec)

void FFlightSpeedHoldSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
		Drift = FFlightDriftState();
	});

	Describe("Forward", [this]()
	{
		It("moves the speed toward the hold at its rate without the thrust", [this]()
		{
			TestEqual(TEXT("60 toward 372 at 250"), Step(FVector(60.0, 0.0, 0.0), Hold(372.f, 250.f)), FVector(62.083333, 0.0, 0.0), 1e-4f);
		});

		It("stops at the hold instead of overshooting", [this]()
		{
			TestEqual(TEXT("371.5 toward 372"), Step(FVector(371.5, 0.0, 0.0), Hold(372.f, 250.f)), FVector(372.0, 0.0, 0.0), 1e-4f);
		});

		It("slows a thrusting ship toward a lower hold", [this]()
		{
			TestEqual(TEXT("372 toward 60 at 446 with the thrust held"), Step(FVector(372.0, 0.0, 0.0), Hold(60.f, 446.f, 1.f)), FVector(368.28333, 0.0, 0.0), 1e-4f);
		});

		It("holds the speed with the handbrake too", [this]()
		{
			TestEqual(TEXT("100 toward 372 with the handbrake"), Step(FVector(100.0, 0.0, 0.0), Hold(372.f, 250.f, 0.f, true)), FVector(102.08333, 0.0, 0.0), 1e-4f);
		});

		It("skips a live boost while the hold runs", [this]()
		{
			Drift.BoostRemaining = 1.f;
			Drift.BoostPower = 1.f;
			TestEqual(TEXT("held at 60"), Step(FVector(60.0, 0.0, 0.0), Hold(60.f, 0.f)), FVector(60.0, 0.0, 0.0), 1e-4f);
			Drift = FFlightDriftState();
			Drift.BoostRemaining = 1.f;
			Drift.BoostPower = 1.f;
			const double Boosted = Step(FVector(60.0, 0.0, 0.0), Plain()).Size();
			TestTrue(*FString::Printf(TEXT("without the hold the boost still raises %.4f above 60"), Boosted), Boosted > 60.0);
		});

		It("leaves the grip to turn a sideways velocity onto the nose", [this]()
		{
			const FVector Next = Step(FVector(0.0, 100.0, 0.0), Hold(100.f, 0.f));
			TestEqual(TEXT("speed kept"), Next.Size(), 100.0, 1e-4);
			TestEqual(TEXT("slip"), SlipDeg(Next), 84.1956, 1e-3);
		});

		It("reads a negative hold and a negative rate as zero", [this]()
		{
			TestEqual(TEXT("200 with a hold of -5 at -10"), Step(FVector(200.0, 0.0, 0.0), Hold(-5.f, -10.f)), FVector(200.0, 0.0, 0.0), 1e-4f);
		});
	});

	Describe("Backward", [this]()
	{
		It("rescales an axial backward split to the hold's speed", [this]()
		{
			TestEqual(TEXT("-372 toward 60 at 446"), Step(FVector(-372.0, 0.0, 0.0), Hold(60.f, 446.f)), FVector(-368.28333, 0.0, 0.0), 1e-4f);
		});

		It("rescales an oblique backward split by its final speed", [this]()
		{
			const FVector Next = Step(FVector(-300.0, 200.0, 0.0), Hold(60.f, 446.f));
			TestEqual(TEXT("speed"), Next.Size(), 356.83846, 1e-4);
		});

		It("never speeds a ship up backward when the hold is above its speed", [this]()
		{
			TestEqual(TEXT("-50 toward 372 at 250"), Step(FVector(-50.0, 0.0, 0.0), Hold(372.f, 250.f)), FVector(-49.83333, 0.0, 0.0), 1e-4f);
		});
	});

	Describe("Off", [this]()
	{
		It("flies exactly like the same command without the hold fields", [this]()
		{
			const FVector Velocities[] = {
				FVector(100.0, 0.0, 0.0),
				FVector(-372.0, 0.0, 0.0),
				FVector(-300.0, 200.0, 0.0),
				FVector(0.0, 100.0, 0.0),
			};
			for (const FVector& Velocity : Velocities)
			{
				FFlightCommand Fields = Plain(0.7f);
				Fields.SpeedHoldMs = 60.f;
				Fields.SpeedHoldRateMs2 = 446.f;
				const FVector With = Step(Velocity, Fields);
				const FVector Without = Step(Velocity, Plain(0.7f));
				TestEqual(TEXT("X"), With.X, Without.X, 0.0);
				TestEqual(TEXT("Y"), With.Y, Without.Y, 0.0);
				TestEqual(TEXT("Z"), With.Z, Without.Z, 0.0);
			}
		});
	});
}

#endif
