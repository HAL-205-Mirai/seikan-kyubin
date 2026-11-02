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

	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

	/** Nose up and banked right by the given degrees, with the heading at +X. */
	static FQuat Att(double PitchDeg, double BankDeg)
	{
		return FQuat(FRotator(PitchDeg, 0.0, 0.0)) * RollRight(BankDeg);
	}

	/** The left stick alone: X turns, Y pitches, the trigger stays released so the thrust never gates anything. */
	static FFlightCommand Stick(float Turn, float Pitch, bool bAutoLevel = false)
	{
		FFlightCommand Command;
		Command.Turn = Turn;
		Command.Pitch = Pitch;
		Command.bAutoLevel = bAutoLevel;
		return Command;
	}

	static float PitchOf(const FQuat& Q)
	{
		float Pitch = 0.f;
		float Roll = 0.f;
		FlightCoreMath::PitchRollDeg(Q, Pitch, Roll);
		return Pitch;
	}

	static float RollOf(const FQuat& Q)
	{
		float Pitch = 0.f;
		float Roll = 0.f;
		FlightCoreMath::PitchRollDeg(Q, Pitch, Roll);
		return Roll;
	}

	/** Heading, deg: atan2 of the nose's flat components. */
	static double HeadingDeg(const FQuat& Q)
	{
		const FVector Forward = Q.GetForwardVector();
		return FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
	}

	/** Yaw rate about world up, deg/s. */
	static double YawRateDeg(const FVector& T)
	{
		return FMath::RadiansToDegrees(T.Z);
	}

	/** Pitch rate about the level right axis, deg/s; nose up is positive. */
	static double PitchRateDeg(const FQuat& Q, const FVector& T)
	{
		return -FMath::RadiansToDegrees(FVector::DotProduct(T, FlightCoreMath::LevelRight(Q)));
	}

	/** Roll rate about the nose, deg/s; roll right is positive. Only meaningful with the pitch at zero. */
	static double BankRateDeg(const FQuat& Q, const FVector& T)
	{
		return -FMath::RadiansToDegrees(FVector::DotProduct(T, Q.GetForwardVector()));
	}

	void ExpectNear(const TCHAR* What, const FVector& Actual, const FVector& Expected, double Tolerance = 1e-3)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	/**
	 * The pitch rate LimitPitch allows, deg/s nose up positive, for a commanded pitch rate about the level right axis
	 * and the current world angular velocity.
	 */
	double LimitedPitchRateDeg(const FQuat& Q, double CommandedDeg, const FVector& W = FVector::ZeroVector) const
	{
		const FVector Right = FlightCoreMath::LevelRight(Q);
		const FVector Target = -Right * FMath::DegreesToRadians(CommandedDeg);
		const FVector Limited = FlightControlMath::LimitPitch(Q, W, Target, C);
		return -FMath::RadiansToDegrees(FVector::DotProduct(Limited, Right));
	}

	/**
	 * Rotation only, driven by FlightControlMath::AngularAccelWorld at Dt; returns the final attitude, with the final
	 * world angular velocity in W. MaxAbsBank and MaxPitch record the largest bank and pitch seen, and should start at
	 * zero. TurnedDeg, when given, collects the heading turned step by step, so a turn past +/-180 deg still adds up.
	 * MinPitch, when given, receives the lowest pitch seen, the starting attitude included.
	 */
	FQuat Fly(FQuat Q, FVector& W, const FFlightCommand& Command, float Seconds, double& MaxAbsBank, double& MaxPitch,
		float Dt = 1.f / 120.f, double* TurnedDeg = nullptr, double* MinPitch = nullptr) const
	{
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		double PreviousHeading = HeadingDeg(Q);
		double Turned = 0.0;
		double LowestPitch = PitchOf(Q);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			W += FlightControlMath::AngularAccelWorld(Q, W, Command, C) * Dt;
			Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
			MaxAbsBank = FMath::Max(MaxAbsBank, FMath::Abs(static_cast<double>(RollOf(Q))));
			MaxPitch = FMath::Max(MaxPitch, FMath::Abs(static_cast<double>(PitchOf(Q))));
			LowestPitch = FMath::Min(LowestPitch, static_cast<double>(PitchOf(Q)));
			const double Heading = HeadingDeg(Q);
			Turned += FMath::UnwindDegrees(static_cast<float>(Heading - PreviousHeading));
			PreviousHeading = Heading;
		}
		if (TurnedDeg)
		{
			*TurnedDeg = Turned;
		}
		if (MinPitch)
		{
			*MinPitch = LowestPitch;
		}
		return Q;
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
		It("shapes the sticks through the stick curve and the trigger through its deadzone, ignoring a negative throttle", [this]()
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
			TestFalse(TEXT("afterburner alone (Space)"), FlightControlMath::ShapeInput(Raw, P, C).bAfterburner);
			Raw.Throttle = 1.f;
			TestTrue(TEXT("afterburner with the trigger / Shift"), FlightControlMath::ShapeInput(Raw, P, C).bAfterburner);
		});
		It("thrusts fully on the thrust button and lights the afterburner only with the trigger", [this]()
		{
			FFlightRawInput Raw;
			Raw.bThrustButton = true;
			Raw.bAfterburner = true;
			const FFlightCommand Alone = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("A alone: full thrust"), Alone.Thrust, 1.f);
			TestFalse(TEXT("A alone: no afterburner"), Alone.bAfterburner);
			Raw.Throttle = 0.3f;
			const FFlightCommand Pulled = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("A with RT: full thrust"), Pulled.Thrust, 1.f);
			TestTrue(TEXT("A with RT: afterburner"), Pulled.bAfterburner);
			Raw.Throttle = 0.03f; // inside TriggerDeadzone (0.05)
			const FFlightCommand Inside = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("A with the trigger inside its deadzone: full thrust"), Inside.Thrust, 1.f);
			TestFalse(TEXT("A with the trigger inside its deadzone: no afterburner"), Inside.bAfterburner);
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
		It("holds the pitch when auto-level is not allowed", [this]()
		{
			FFlightRawInput Raw;
			Raw.bAllowAutoLevel = false;
			TestFalse(TEXT("centred stick"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
			Raw.bAutoLevel = true;
			TestFalse(TEXT("button held"), FlightControlMath::ShapeInput(Raw, P, C).bAutoLevel);
			TestTrue(TEXT("default still levels a centred stick"), FlightControlMath::ShapeInput(FFlightRawInput(), P, C).bAutoLevel);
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
		It("passes the handbrake through and keeps the afterburner dark while it is held", [this]()
		{
			FFlightRawInput Raw;
			Raw.bHandbrake = true;
			const FFlightCommand Held = FlightControlMath::ShapeInput(Raw, P, C);
			TestTrue(TEXT("C / pad B passes through"), Held.bHandbrake);
			Raw.bAfterburner = true;
			Raw.Throttle = 1.f;
			const FFlightCommand Pulled = FlightControlMath::ShapeInput(Raw, P, C);
			TestFalse(TEXT("trigger pulled: afterburner stays dark"), Pulled.bAfterburner);
			TestTrue(TEXT("handbrake still held"), Pulled.bHandbrake);
			TestEqual(TEXT("the thrust itself is untouched"), Pulled.Thrust, 1.f);
		});
		It("changes nothing else in the command with the handbrake", [this]()
		{
			FFlightRawInput Raw;
			Raw.Pitch = 0.7f;
			Raw.Turn = -0.4f;
			Raw.Throttle = 0.525f; // shaped to 0.5
			const FFlightCommand Without = FlightControlMath::ShapeInput(Raw, P, C);
			Raw.bHandbrake = true;
			const FFlightCommand With = FlightControlMath::ShapeInput(Raw, P, C);
			TestEqual(TEXT("pitch"), With.Pitch, Without.Pitch, 1e-6f);
			TestEqual(TEXT("turn"), With.Turn, Without.Turn, 1e-6f);
			TestEqual(TEXT("thrust"), With.Thrust, Without.Thrust, 1e-6f);
			TestTrue(TEXT("afterburner unchanged"), With.bAfterburner == Without.bAfterburner);
			TestTrue(TEXT("auto-level unchanged"), With.bAutoLevel == Without.bAutoLevel);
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
		It("floors a negative TopSpeed at 0", [this]()
		{
			C.TopSpeed = -10.f;
			TestEqual(TEXT("normal"), FlightControlMath::SpeedLimit(false, C), 0.0, 1e-9);
			TestEqual(TEXT("afterburner"), FlightControlMath::SpeedLimit(true, C), 0.0, 1e-9);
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

	Describe("Pitch limit", [this]()
	{
		It("slows the pitch to a stop at MaxPitch and pulls back past it", [this]()
		{
			const double Lim = C.MaxPitch;
			TestEqual(TEXT("5 below the limit"), LimitedPitchRateDeg(FQuat(FRotator(Lim - 5.0, 0.0, 0.0)), 65.0), 12.5, 1e-3);
			TestEqual(TEXT("at the limit"), LimitedPitchRateDeg(FQuat(FRotator(Lim, 0.0, 0.0)), 65.0), 0.0, 1e-3);
			TestEqual(TEXT("5 below, down is full rate"), LimitedPitchRateDeg(FQuat(FRotator(Lim - 5.0, 0.0, 0.0)), -65.0), -65.0, 1e-3);
			TestEqual(TEXT("10 past, idle pulls down"), LimitedPitchRateDeg(FQuat(FRotator(Lim + 10.0, 0.0, 0.0)), 0.0), -25.0, 1e-3);
			TestEqual(TEXT("5 inside -limit, down"), LimitedPitchRateDeg(FQuat(FRotator(-(Lim - 5.0), 0.0, 0.0)), -65.0), -12.5, 1e-3);
			TestEqual(TEXT("10 past -limit, idle pulls up"), LimitedPitchRateDeg(FQuat(FRotator(-(Lim + 10.0), 0.0, 0.0)), 0.0), 25.0, 1e-3);
		});

		It("slows the pitch by PitchLimitGain", [this]()
		{
			C.PitchLimitGain = 1.f;
			TestEqual(TEXT("5 below the limit"), LimitedPitchRateDeg(FQuat(FRotator(C.MaxPitch - 5.0, 0.0, 0.0)), 65.0), 5.0, 1e-3);
		});

		It("floors a negative PitchLimitGain so the limit cannot lock the nose up", [this]()
		{
			C.PitchLimitGain = -2.5f;
			// A floored gain of 0 clamps every command to 0: the nose holds its pitch.
			TestEqual(TEXT("0 holds the pitch"), LimitedPitchRateDeg(FQuat::Identity, 65.0), 0.0, 1e-6);
		});

		It("leads the limit by the current pitch rate over ControlInterpSpeed", [this]()
		{
			const double Lim = C.MaxPitch;
			const FVector Rising(0.0, FMath::DegreesToRadians(-50.0), 0.0);
			TestEqual(TEXT("20 below, rising at 50"), LimitedPitchRateDeg(FQuat(FRotator(Lim - 20.0, 0.0, 0.0)), 65.0, Rising), 25.0, 1e-3);
			const FVector Turning(0.0, 0.0, FMath::DegreesToRadians(60.0));
			TestEqual(TEXT("a flat turn is no pitch rate"), LimitedPitchRateDeg(FQuat(FRotator(Lim - 5.0, 0.0, 0.0)), 65.0, Turning), 12.5, 1e-3);
		});

		It("limits the nose's world pitch, not the body pitch axis, so a pull in a steep bank is not held back", [this]()
		{
			// A banked pull turns the nose about its body right axis, which at 90 deg of bank points straight down: the
			// target has no level right component at all, so the limit leaves the whole pull alone.
			const double Lim = C.MaxPitch;
			const FQuat Banked = FQuat(FRotator(Lim - 2.0, 0.0, 0.0)) * RollRight(90.0);
			const FVector Pull = Banked.RotateVector(FlightCoreMath::PilotRatesToAngVel(FVector(0.0, 65.0, 0.0)));
			ExpectNear(TEXT("banked 90 near the limit: the full pull"), FlightControlMath::LimitPitch(Banked, FVector::ZeroVector, Pull, C), Pull, 1e-6);
			TestEqual(TEXT("wings level 2 below the limit: held back"), LimitedPitchRateDeg(FQuat(FRotator(Lim - 2.0, 0.0, 0.0)), 65.0), 5.0, 1e-3);
		});

		It("clamps MaxPitch to FlightCoreLimits::MaxPitch", [this]()
		{
			C.MaxPitch = 120.f;
			TestEqual(TEXT("1 deg from 85"), LimitedPitchRateDeg(FQuat(FRotator(84.0, 0.0, 0.0)), 65.0), 2.5, 1e-3);
		});
	});

	Describe("Rotation", [this]()
	{
		It("turns flat about world up at TurnRate, with or without thrust", [this]()
		{
			const FVector T = FlightControlMath::TargetAngVelWorld(FQuat::Identity, FVector::ZeroVector, Stick(1.f, 0.f), C);
			TestEqual(TEXT("yaw"), YawRateDeg(T), 60.0, 1e-6);
			TestTrue(TEXT("only about world up"), FVector(T.X, T.Y, 0.0).IsNearlyZero(1e-9));
		});

		It("turns at TurnRate x DriftTurnMultiplier with the handbrake, TurnRate without", [this]()
		{
			FFlightCommand Held = Stick(1.f, 0.f);
			Held.bHandbrake = true;
			TestEqual(TEXT("with the handbrake: 60 x 1.5"), YawRateDeg(FlightControlMath::TargetAngVelWorld(FQuat::Identity, FVector::ZeroVector, Held, C)), 90.0, 1e-6);
			TestEqual(TEXT("without"), YawRateDeg(FlightControlMath::TargetAngVelWorld(FQuat::Identity, FVector::ZeroVector, Stick(1.f, 0.f), C)), 60.0, 1e-6);
		});

		It("floors a negative DriftTurnMultiplier at no turn, not a reversed one", [this]()
		{
			C.DriftTurnMultiplier = -2.f;
			FFlightCommand Held = Stick(1.f, 0.f);
			Held.bHandbrake = true;
			TestEqual(TEXT("no turn"), YawRateDeg(FlightControlMath::TargetAngVelWorld(FQuat::Identity, FVector::ZeroVector, Held, C)), 0.0, 1e-9);
		});

		It("turns flat with the nose up", [this]()
		{
			const FQuat Q = Att(40.0, 0.0);
			const FVector T = FlightControlMath::TargetAngVelWorld(Q, FVector::ZeroVector, Stick(-1.f, 0.f), C);
			TestEqual(TEXT("yaw left about world up"), YawRateDeg(T), -60.0, 1e-6);
			TestEqual(TEXT("no pitch"), PitchRateDeg(Q, T), 0.0, 1e-6);
			TestTrue(TEXT("only about world up"), FVector(T.X, T.Y, 0.0).IsNearlyZero(1e-9));
		});

		It("pitches about the level right axis at PitchRate", [this]()
		{
			TestEqual(TEXT("level, full pull"), PitchRateDeg(FQuat::Identity, FlightControlMath::TargetAngVelWorld(FQuat::Identity, FVector::ZeroVector, Stick(0.f, 1.f), C)), 65.0, 1e-6);
			TestEqual(TEXT("2 below the limit: slowed"), PitchRateDeg(Att(C.MaxPitch - 2.0, 0.0), FlightControlMath::TargetAngVelWorld(Att(C.MaxPitch - 2.0, 0.0), FVector::ZeroVector, Stick(0.f, 1.f), C)), 5.0, 1e-3);
		});

		It("levels the pitch by AutoLevelGain, capped at PitchRate", [this]()
		{
			TestEqual(TEXT("10 up"), PitchRateDeg(Att(10.0, 0.0), FlightControlMath::TargetAngVelWorld(Att(10.0, 0.0), FVector::ZeroVector, Stick(0.f, 0.f, true), C)), -25.0, 1e-3);
			TestEqual(TEXT("30 up"), PitchRateDeg(Att(30.0, 0.0), FlightControlMath::TargetAngVelWorld(Att(30.0, 0.0), FVector::ZeroVector, Stick(0.f, 0.f, true), C)), -65.0, 1e-3);
		});

		It("rolls the wings back to level by AutoLevelGain, capped at 140 deg/s", [this]()
		{
			TestEqual(TEXT("20 right"), BankRateDeg(Att(0.0, 20.0), FlightControlMath::TargetAngVelWorld(Att(0.0, 20.0), FVector::ZeroVector, Stick(0.f, 0.f), C)), -50.0, 1e-3);
			TestEqual(TEXT("80 left"), BankRateDeg(Att(0.0, -80.0), FlightControlMath::TargetAngVelWorld(Att(0.0, -80.0), FVector::ZeroVector, Stick(0.f, 0.f), C)), 140.0, 1e-3);
		});

		It("floors a negative AutoLevelGain so the level-off cannot reverse", [this]()
		{
			C.AutoLevelGain = -2.5f;
			const FQuat Nose = Att(10.0, 0.0);
			TestEqual(TEXT("pitch rate"), PitchRateDeg(Nose, FlightControlMath::TargetAngVelWorld(Nose, FVector::ZeroVector, Stick(0.f, 0.f, true), C)), 0.0, 1e-6);
			const FQuat Banked = Att(0.0, 20.0);
			TestEqual(TEXT("bank rate"), BankRateDeg(Banked, FlightControlMath::TargetAngVelWorld(Banked, FVector::ZeroVector, Stick(0.f, 0.f), C)), 0.0, 1e-6);
		});

		It("flies the target through the rate controller with its own gain and cap", [this]()
		{
			ExpectNear(TEXT("from rest"), FlightControlMath::AngularAccelWorld(FQuat::Identity, FVector::ZeroVector, Stick(1.f, 0.f), C),
				FlightCoreMath::PilotRatesToAngVel(FVector(0.0, 0.0, 300.0)));
			C.ControlInterpSpeed = 2.f;
			ExpectNear(TEXT("its own gain"), FlightControlMath::AngularAccelWorld(FQuat::Identity, FVector::ZeroVector, Stick(1.f, 0.f), C),
				FlightCoreMath::PilotRatesToAngVel(FVector(0.0, 0.0, 120.0)));
		});

		It("keeps the turn's swing within the accel cap", [this]()
		{
			C.MaxAngularAccel = 0.f;
			const FVector Accel = FlightControlMath::AngularAccelWorld(Att(20.0, 60.0), FVector(3.0, -2.0, 4.0), Stick(1.f, 1.f), C);
			TestTrue(TEXT("no swing past the cap"), Accel.IsNearlyZero(1e-9));
		});

		It("stays finite with degenerate tuning", [this]()
		{
			C.ControlInterpSpeed = 0.f; C.AutoLevelGain = 0.f; C.MaxPitch = 0.f; C.TurnRate = 0.f; C.PitchRate = 0.f;
			for (const FQuat& Q : { Att(90.0, 0.0), Att(-89.0, 30.0), Att(0.0, 180.0) })
			{
				TestFalse(TEXT("finite"), FlightControlMath::AngularAccelWorld(Q, FVector(0.1, -0.2, 0.3), Stick(1.f, 1.f), C).ContainsNaN());
			}
		});
	});

	Describe("Rotation (simulated)", [this]()
	{
		It("turns flat at TurnRate and keeps the wings level", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 30.f })
			{
				FQuat Q = FQuat::Identity;
				FVector W = FVector::ZeroVector;
				double MaxAbsBank = 0.0;
				double MaxPitch = 0.0;
				double Turned = 0.0;
				Q = Fly(Q, W, Stick(1.f, 0.f), 2.f, MaxAbsBank, MaxPitch, Dt, &Turned);
				// The semi-implicit Fly lags the turn by 1 / ControlInterpSpeed less a step, so the discrete heading is not 108.
				const double Expected = C.TurnRate * 2.0 - C.TurnRate * (1.0 / C.ControlInterpSpeed - Dt);
				TestEqual(*FString::Printf(TEXT("%.0f Hz: heading"), 1.f / Dt), Turned, Expected, 0.5);
				TestTrue(*FString::Printf(TEXT("%.0f Hz: wings level, %.4f"), 1.f / Dt, MaxAbsBank), MaxAbsBank < 0.1);
				TestTrue(*FString::Printf(TEXT("%.0f Hz: pitch %.4f"), 1.f / Dt, PitchOf(Q)), FMath::Abs(PitchOf(Q)) < 0.1);
			}
		});

		It("with the handbrake the yaw rate reaches up to TurnRate x DriftTurnMultiplier and the wings stay level", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 30.f })
			{
				FFlightCommand Held = Stick(1.f, 0.f);
				Held.bHandbrake = true;
				FQuat Q = FQuat::Identity;
				FVector W = FVector::ZeroVector;
				double MaxAbsBank = 0.0;
				double MaxPitch = 0.0;
				Q = Fly(Q, W, Held, 2.f, MaxAbsBank, MaxPitch, Dt);
				TestEqual(*FString::Printf(TEXT("%.0f Hz: yaw rate %.4f"), 1.f / Dt, YawRateDeg(W)), YawRateDeg(W),
					C.TurnRate * static_cast<double>(C.DriftTurnMultiplier), 1.0);
				TestTrue(*FString::Printf(TEXT("%.0f Hz: wings level, %.4f"), 1.f / Dt, MaxAbsBank), MaxAbsBank < 1.0);
				TestTrue(*FString::Printf(TEXT("%.0f Hz: pitch %.4f"), 1.f / Dt, PitchOf(Q)), FMath::Abs(PitchOf(Q)) < 0.1);
			}
		});

		It("turns in place without moving", [this]()
		{
			FQuat Q = FQuat::Identity;
			FVector W = FVector::ZeroVector;
			FVector VelocityMs = FVector::ZeroVector;
			double MaxAbsBank = 0.0;
			double MaxPitch = 0.0;
			const FFlightCommand Command = Stick(1.f, 0.f);
			const float Dt = 1.f / 120.f;
			const int32 Steps = FMath::RoundToInt(2.f / Dt);
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				W += FlightControlMath::AngularAccelWorld(Q, W, Command, C) * Dt;
				Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
				VelocityMs += FlightControlMath::LinearAccelWorld(Q, VelocityMs * FlightCoreMath::CmPerMeter, Command, C, Dt) / FlightCoreMath::CmPerMeter * Dt;
				MaxAbsBank = FMath::Max(MaxAbsBank, FMath::Abs(static_cast<double>(RollOf(Q))));
				MaxPitch = FMath::Max(MaxPitch, FMath::Abs(static_cast<double>(PitchOf(Q))));
			}
			TestTrue(*FString::Printf(TEXT("turned while standing still, %.1f"), HeadingDeg(Q)), FMath::Abs(HeadingDeg(Q)) > 90.0);
			TestTrue(TEXT("velocity stays exactly zero"), VelocityMs == FVector::ZeroVector);
		});

		It("holds the nose at MaxPitch while the stick stays pulled", [this]()
		{
			FQuat Q = FQuat::Identity;
			FVector W = FVector::ZeroVector;
			double MaxAbsBank = 0.0;
			double MaxPitch = 0.0;
			Q = Fly(Q, W, Stick(0.f, 1.f), 4.f, MaxAbsBank, MaxPitch);
			TestTrue(*FString::Printf(TEXT("peak %.3f does not overshoot"), MaxPitch), MaxPitch < static_cast<double>(C.MaxPitch) + 0.5);
			TestEqual(TEXT("settles at the limit"), static_cast<double>(PitchOf(Q)), static_cast<double>(C.MaxPitch), 0.5);
			TestTrue(TEXT("wings level"), MaxAbsBank < 0.1);
		});

		It("levels the pitch once it is centred, while turning", [this]()
		{
			FQuat Q = Att(40.0, 0.0);
			FVector W = FVector::ZeroVector;
			double MaxAbsBank = 0.0;
			double MaxPitch = 0.0;
			double Turned = 0.0;
			// A centred pitch means the level-off, as the pilot's shaping sets it.
			Q = Fly(Q, W, Stick(1.f, 0.f, true), 4.f, MaxAbsBank, MaxPitch, 1.f / 120.f, &Turned);
			TestTrue(*FString::Printf(TEXT("pitch %.3f levelled"), PitchOf(Q)), FMath::Abs(PitchOf(Q)) < 1.0);
			TestTrue(*FString::Printf(TEXT("wings nearly level, %.3f"), MaxAbsBank), MaxAbsBank < 0.5);
			TestTrue(*FString::Printf(TEXT("settles level, %.3f"), RollOf(Q)), FMath::Abs(RollOf(Q)) < 0.5);
			TestTrue(*FString::Printf(TEXT("still turned %.1f"), Turned), Turned > 150.0);
		});

		It("pitches and turns at once with the wings nearly level", [this]()
		{
			for (const float Sign : { 1.f, -1.f })
			{
				FQuat Q = FQuat::Identity;
				FVector W = FVector::ZeroVector;
				double MaxAbsBank = 0.0;
				double MaxPitch = 0.0;
				Q = Fly(Q, W, Stick(Sign, Sign), 3.f, MaxAbsBank, MaxPitch);
				TestTrue(*FString::Printf(TEXT("sign %.0f: wings nearly level, %.3f"), Sign, MaxAbsBank), MaxAbsBank < 0.5);
				TestEqual(*FString::Printf(TEXT("sign %.0f: settles at the limit"), Sign), static_cast<double>(PitchOf(Q)), static_cast<double>(C.MaxPitch) * Sign, 1.0);
			}
		});

		It("brings knocked wings back to level", [this]()
		{
			struct FKnock
			{
				FQuat Q;
				FVector W;
			};
			const TArray<FKnock> Starts = {
				{ Att(20.0, 60.0), FVector::ZeroVector },
				{ Att(-30.0, -150.0), FVector::ZeroVector },
				{ Att(20.0, 60.0), FVector(3.0, -2.0, 4.0) },
			};
			for (int32 Index = 0; Index < Starts.Num(); ++Index)
			{
				FQuat Q = Starts[Index].Q;
				FVector W = Starts[Index].W;
				double MaxAbsBank = 0.0;
				double MaxPitch = 0.0;
				Q = Fly(Q, W, Stick(0.f, 0.f, true), 4.f, MaxAbsBank, MaxPitch);
				TestFalse(*FString::Printf(TEXT("start %d finite"), Index), W.ContainsNaN() || Q.ContainsNaN());
				TestTrue(*FString::Printf(TEXT("start %d bank %.3f"), Index, RollOf(Q)), FMath::Abs(RollOf(Q)) < 0.5);
				TestTrue(*FString::Printf(TEXT("start %d pitch %.3f"), Index, PitchOf(Q)), FMath::Abs(PitchOf(Q)) < 1.0);
				TestTrue(*FString::Printf(TEXT("start %d settled, %.3f deg/s"), Index, FMath::RadiansToDegrees(W.Size())), FMath::RadiansToDegrees(W.Size()) < 1.0);
			}
		});

		It("keeps pitching with the stick while knocked wings come back", [this]()
		{
			// Banked 90 deg at 60 deg up with a light pull: rolling back to level must not push the nose down.
			FQuat Q = Att(60.0, 90.0);
			FVector W = FVector::ZeroVector;
			double MaxAbsBank = 0.0;
			double MaxPitch = 0.0;
			double MinPitch = 0.0;
			Q = Fly(Q, W, Stick(0.f, 0.1f), 1.f, MaxAbsBank, MaxPitch, 1.f / 120.f, nullptr, &MinPitch);
			TestTrue(*FString::Printf(TEXT("never drops below the start, %.3f"), MinPitch), MinPitch >= 60.0 - 0.01);
			TestTrue(*FString::Printf(TEXT("final pitch %.3f"), PitchOf(Q)), PitchOf(Q) > 64.0);
		});
	});
}

#endif
