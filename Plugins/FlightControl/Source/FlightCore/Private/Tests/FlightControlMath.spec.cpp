#include "Misc/AutomationTest.h"
#include "FlightInput.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightControlMathSpec, "FlightControl.Core.FlightControlMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;
	FFlightControlParams C;

	static FFlightCommand Cmd(float Thrust, bool bAfterburner = false)
	{
		FFlightCommand Out;
		Out.Thrust = Thrust;
		Out.bAfterburner = bAfterburner;
		return Out;
	}

	/**
	 * Translation only, 120 Hz by default, nose fixed at +X; returns the final velocity in m/s and records the
	 * lowest and highest forward speed seen along the way.
	 */
	FVector Fly(FVector VelocityMs, const FFlightCommand& Command, float Seconds, double* MinForward = nullptr, double* MaxForward = nullptr, float Dt = 1.f / 120.f) const
	{
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			VelocityMs += FlightControlMath::LinearAccelWorld(FQuat::Identity, VelocityMs * FlightCoreMath::CmPerMeter, Command, C, Dt) / FlightCoreMath::CmPerMeter * Dt;
			if (MinForward)
			{
				*MinForward = FMath::Min(*MinForward, VelocityMs.X);
			}
			if (MaxForward)
			{
				*MaxForward = FMath::Max(*MaxForward, VelocityMs.X);
			}
		}
		return VelocityMs;
	}

END_DEFINE_SPEC(FFlightControlMathSpec)

void FFlightControlMathSpec::Define()
{
	BeforeEach([this]()
	{
		P = FFlightBodyParams();
		C = FFlightControlParams();
	});

	Describe("Input", [this]()
	{
		It("shapes the sticks like Jet and the trigger through its deadzone, ignoring a negative throttle", [this]()
		{
			FFlightRawInput Raw;
			Raw.Pitch = 1.f;
			Raw.Turn = 1.f;
			Raw.Throttle = 0.5f;
			const FFlightCommand Out = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("pitch"), Out.Pitch, 1.f, 1e-6f);
			TestEqual(TEXT("turn"), Out.Turn, 1.f, 1e-6f);
			TestEqual(TEXT("half pull"), Out.Thrust, (0.5f - 0.05f) / 0.95f, 1e-5f);

			Raw.Throttle = 0.04f;
			TestEqual(TEXT("inside the deadzone"), FlightControlMath::ShapeInput(Raw, P, C).Thrust, 0.f);

			Raw.Throttle = -1.f;
			TestEqual(TEXT("no reverse"), FlightControlMath::ShapeInput(Raw, P, C).Thrust, 0.f);
		});
		It("reverses the pitch with its own bInvertPitch", [this]()
		{
			FFlightRawInput Raw;
			Raw.Pitch = 1.f;
			C.bInvertPitch = true;
			TestEqual(TEXT("inverted"), FlightControlMath::ShapeInput(Raw, P, C).Pitch, -1.f, 1e-6f);
		});
		It("lights the afterburner only while the trigger is pulled", [this]()
		{
			FFlightRawInput Raw;
			Raw.bAfterburner = true;
			TestFalse(TEXT("A alone"), FlightControlMath::ShapeInput(Raw, P, C).bAfterburner);
			Raw.Throttle = 1.f;
			TestTrue(TEXT("A with RT"), FlightControlMath::ShapeInput(Raw, P, C).bAfterburner);
		});
		It("steers with the trigger released and never rolls", [this]()
		{
			FFlightRawInput Raw;
			Raw.Pitch = 1.f;
			Raw.Turn = -1.f;
			const FFlightCommand Out = FlightControlMath::ShapeInput(Raw, P, C);
			TestTrue(TEXT("pitch and turn live"), Out.Pitch == 1.f && Out.Turn == -1.f);
			TestFalse(TEXT("pitch held: no level-off"), Out.bAutoLevel);
		});
		It("levels the pitch whenever it is centred, turning or not, thrusting or not", [this]()
		{
			FFlightRawInput Raw;
			Raw.Turn = 1.f;
			TestTrue(TEXT("turning, no thrust"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
			Raw.Throttle = 1.f;
			TestTrue(TEXT("turning, thrusting"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
			Raw.Pitch = 0.3f;
			TestFalse(TEXT("pitch pushed"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
			Raw.bAutoLevel = true;
			TestTrue(TEXT("button"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
		});
		It("passes the thrust and the afterburner through", [this]()
		{
			FFlightRawInput Raw;
			Raw.Throttle = 0.525f; // (0.525 - 0.05) / 0.95 = 0.5
			Raw.bAfterburner = true;
			const FFlightCommand Out = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("thrust"), Out.Thrust, 0.5f, 1e-5f);
			TestTrue(TEXT("afterburner"), Out.bAfterburner);
		});
	});

	Describe("Translation", [this]()
	{
		It("limits the forward speed to TopSpeed, times AfterburnerMultiplier on afterburner", [this]()
		{
			TestEqual(TEXT("normal"), FlightControlMath::SpeedLimit(false, C), 120.0, 1e-9);
			TestEqual(TEXT("afterburner"), FlightControlMath::SpeedLimit(true, C), 216.0, 1e-4);
			C.AfterburnerMultiplier = 0.5f;
			TestEqual(TEXT("never slower"), FlightControlMath::SpeedLimit(true, C), 120.0, 1e-9);
		});
		It("accelerates by the pull, slows by Deceleration and never passes the target in a step", [this]()
		{
			const float Dt = 1.f / 120.f;
			TestEqual(TEXT("full from rest"), FlightControlMath::ForwardAccel(0.0, Cmd(1.f), C, Dt), 20.0, 1e-6);
			TestEqual(TEXT("half from rest"), FlightControlMath::ForwardAccel(0.0, Cmd(0.5f), C, Dt), 10.0, 1e-6);
			TestEqual(TEXT("at the top"), FlightControlMath::ForwardAccel(120.0, Cmd(1.f), C, Dt), 0.0, 1e-6);
			TestEqual(TEXT("just under the top"), FlightControlMath::ForwardAccel(119.9, Cmd(1.f), C, Dt), 12.0, 1e-3);
			TestEqual(TEXT("over the top"), FlightControlMath::ForwardAccel(200.0, Cmd(1.f), C, Dt), -20.0, 1e-6);
			TestEqual(TEXT("released"), FlightControlMath::ForwardAccel(50.0, Cmd(0.f), C, Dt), -20.0, 1e-6);
			TestEqual(TEXT("released near rest"), FlightControlMath::ForwardAccel(0.05, Cmd(0.f), C, Dt), -6.0, 1e-3);
			TestEqual(TEXT("released, drifting backward"), FlightControlMath::ForwardAccel(-30.0, Cmd(0.f), C, Dt), 20.0, 1e-6);
			TestEqual(TEXT("no step, no bound"), FlightControlMath::ForwardAccel(0.05, Cmd(0.f), C, 0.f), -20.0, 1e-6);
		});
		It("stops a backward drift at least as hard with a light pull as with the trigger released", [this]()
		{
			const float Dt = 1.f / 120.f;
			TestEqual(TEXT("light pull"), FlightControlMath::ForwardAccel(-30.0, Cmd(0.05f), C, Dt), 20.0, 1e-6);
			TestEqual(TEXT("full pull"), FlightControlMath::ForwardAccel(-30.0, Cmd(1.f), C, Dt), 20.0, 1e-6);
		});
		It("reaches TopSpeed at full thrust in TopSpeed / Acceleration and holds it", [this]()
		{
			double Max = 0.0;
			TestEqual(TEXT("5.9 s"), Fly(FVector::ZeroVector, Cmd(1.f), 5.9f).X, 118.0, 0.2);
			TestEqual(TEXT("8 s"), Fly(FVector::ZeroVector, Cmd(1.f), 8.f, nullptr, &Max).X, 120.0, 1e-3);
			TestTrue(*FString::Printf(TEXT("never over, max %.4f"), Max), Max <= 120.0 + 1e-3);
		});
		It("takes twice as long at half thrust, to the same top speed", [this]()
		{
			TestEqual(TEXT("6 s"), Fly(FVector::ZeroVector, Cmd(0.5f), 6.f).X, 60.0, 0.1);
			TestEqual(TEXT("13 s"), Fly(FVector::ZeroVector, Cmd(0.5f), 13.f).X, 120.0, 1e-3);
		});
		It("slows to a stop and hovers once the trigger is released", [this]()
		{
			double Min = 1e9;
			TestEqual(TEXT("stopped"), Fly(FVector(120.0, 0.0, 0.0), Cmd(0.f), 6.5f, &Min).X, 0.0, 1e-4);
			TestTrue(*FString::Printf(TEXT("never backward, min %.6f"), Min), Min >= -1e-6);
		});
		It("raises the top speed on afterburner and slows back at Deceleration when it is let go", [this]()
		{
			const FVector Burning = Fly(FVector(120.0, 0.0, 0.0), Cmd(1.f, true), 6.f);
			TestEqual(TEXT("afterburner top"), Burning.X, 216.0, 1e-3);
			double Min = 1e9;
			TestEqual(TEXT("back to the top"), Fly(Burning, Cmd(1.f), 5.f, &Min).X, 120.0, 1e-3);
			TestTrue(TEXT("not below the top"), Min >= 120.0 - 1e-3);
		});
		It("pulls sideslip back onto the nose without reversing it", [this]()
		{
			const FVector V = Fly(FVector(0.0, 30.0, 0.0), Cmd(0.f), 1.f);
			TestTrue(*FString::Printf(TEXT("sideslip gone, %.5f"), V.Y), V.Y >= 0.0 && V.Y < 0.02);
			C.AlignGain = 1000.f;
			TestEqual(TEXT("one 30 Hz step"), Fly(FVector(0.0, 30.0, 0.0), Cmd(0.f), 1.f / 30.f, nullptr, nullptr, 1.f / 30.f).Y, 0.0, 1e-6);
		});
		It("brings a backward drift to rest without passing zero", [this]()
		{
			double Max = -1e9;
			TestEqual(TEXT("stopped"), Fly(FVector(-30.0, 0.0, 0.0), Cmd(0.f), 1.6f, nullptr, &Max).X, 0.0, 1e-4);
			TestTrue(TEXT("never forward"), Max <= 1e-6);
		});
		It("has no gravity", [this]()
		{
			TestTrue(TEXT("at rest stays at rest"), Fly(FVector::ZeroVector, Cmd(0.f), 3.f).IsNearlyZero(1e-9));
		});
		It("stays finite with edge tuning", [this]()
		{
			C.Acceleration = 0.f;
			C.Deceleration = 0.f;
			C.TopSpeed = 0.f;
			C.AlignGain = 0.f;
			C.AfterburnerMultiplier = 0.f;
			for (const float Dt : { 0.f, 1.f / 120.f })
			{
				for (const double Speed : { -50.0, 0.0, 50.0 })
				{
					TestFalse(TEXT("forward finite"), FMath::IsNaN(FlightControlMath::ForwardAccel(Speed, Cmd(1.f, true), C, Dt)));
					TestFalse(TEXT("world finite"), FlightControlMath::LinearAccelWorld(FQuat::Identity, FVector(Speed, 40.0, -10.0) * 100.0, Cmd(1.f, true), C, Dt).ContainsNaN());
				}
			}
		});
	});
}

#endif
