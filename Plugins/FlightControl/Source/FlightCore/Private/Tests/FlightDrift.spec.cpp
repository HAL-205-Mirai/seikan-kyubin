#include "Misc/AutomationTest.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDriftSpec, "FlightControl.Core.FlightDrift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;
	FFlightControlParams C;
	FQuat Q = FQuat::Identity;
	FVector W = FVector::ZeroVector;
	FVector V = FVector::ZeroVector;
	FFlightDriftState Drift;

	static FFlightCommand Cmd(float Thrust = 0.f, float Turn = 0.f, bool bHandbrake = false)
	{
		FFlightCommand Out;
		Out.Thrust = Thrust;
		Out.Turn = Turn;
		Out.bHandbrake = bHandbrake;
		// The pilot leaves the pitch centred, so its shaping levels off: hold the attitude level like it does.
		Out.bAutoLevel = true;
		return Out;
	}

	/** A ship nose +X, level, at rest in rotation, at StartSpeedMs along +X, with a fresh drift state. */
	void ResetShip(float StartSpeedMs = 120.f)
	{
		Q = FQuat::Identity;
		W = FVector::ZeroVector;
		V = FVector(StartSpeedMs, 0.0, 0.0);
		Drift = FFlightDriftState();
	}

	/** One physics step the way AsyncPhysicsTickActor flies it: the law first, then the rotation from its stepped state, then integrate. */
	void Step(const FFlightCommand& Command, float Dt, bool bCancelled = false)
	{
		const FVector Accel = FlightControlMath::LinearAccelWorld(Drift, Q, V * FlightCoreMath::CmPerMeter, Command, bCancelled, C, Dt);
		const FVector Alpha = FlightControlMath::AngularAccelWorld(Q, W, Command, C, Drift, V);
		W += Alpha * Dt;
		Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
		V += Accel / FlightCoreMath::CmPerMeter * Dt;
	}

	/** Holds one command for Seconds at Dt. */
	void Run(float Thrust, float Turn, bool bHandbrake, float Seconds, float Dt, bool bCancelled = false)
	{
		const FFlightCommand Command = Cmd(Thrust, Turn, bHandbrake);
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Step(Command, Dt, bCancelled);
		}
	}

	/** Speed, m/s. */
	double SpeedMs() const
	{
		return V.Size();
	}

	/** The slip between the velocity and the nose, deg; 0 below the tiny-speed floor. */
	double SlipDeg() const
	{
		const double Speed = SpeedMs();
		if (Speed < 1e-4)
		{
			return 0.0;
		}
		const FVector Nose = Q.GetForwardVector();
		const double CosAngle = FMath::Clamp(FVector::DotProduct(V, Nose) / Speed, -1.0, 1.0);
		return FMath::RadiansToDegrees(FMath::Acos(CosAngle));
	}

	/** Velocity heading, deg. */
	double VelHeadingDeg() const
	{
		return FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
	}

	/** A 2.5 s drift to one side at Dt, flown fresh from 120 m/s, with its marks checked; returns the slip seen. */
	double DriftToSlideAngle(float Dt, float Turn = 1.f)
	{
		ResetShip(120.f);
		Run(1.f, Turn, true, 2.5f, Dt);
		const double Slip = SlipDeg();
		const FString What = FString::Printf(TEXT("%.0f Hz: "), 1.f / Dt);
		TestTrue(*(What + FString::Printf(TEXT("slip %.4f within 5 of the slide angle"), Slip)), FMath::Abs(Slip - C.DriftAngleDeg) < 5.0);
		TestTrue(*(What + TEXT("drifting")), Drift.bDrifting);
		TestTrue(*(What + FString::Printf(TEXT("charge %.4f s over 2"), Drift.ChargeSeconds)), Drift.ChargeSeconds > 2.f);
		TestTrue(*(What + FString::Printf(TEXT("speed %.4f settled on DriftMaxSpeed"), SpeedMs())), FMath::Abs(SpeedMs() - C.DriftMaxSpeed) < 0.5);
		return Slip;
	}

	/** A SlideSeconds drift to one side at Dt (3.5 s reaches level 3), then one release step with the throttle held (or without, per ReleaseThrust). */
	void DriftAndRelease(float Dt, float ReleaseThrust = 1.f, bool bCancelled = false, float SlideSeconds = 2.5f, float Turn = 1.f)
	{
		ResetShip(120.f);
		Run(1.f, Turn, true, SlideSeconds, Dt);
		Step(Cmd(ReleaseThrust, 0.f, false), Dt, bCancelled);
	}

	/** Holds the handbrake with the stick at Turn for Seconds in 1/60 s steps of UpdateDrift alone, at a fixed speed (m/s) along a +X nose. */
	void HoldHandbrake(float Seconds, float Turn = 1.f, float SpeedMsValue = 40.f, float Thrust = 1.f)
	{
		const FVector Velocity = FVector(SpeedMsValue, 0.0, 0.0);
		const float Dt = 1.f / 60.f;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			FlightControlMath::UpdateDrift(Drift, Velocity, Cmd(Thrust, Turn, true), false, C, Dt);
		}
	}

	/** One step with the handbrake released, at a speed along the nose. */
	void ReleaseHandbrake(float Thrust = 1.f, float SpeedMsValue = 40.f, bool bCancelled = false)
	{
		FlightControlMath::UpdateDrift(Drift, FVector(SpeedMsValue, 0.0, 0.0), Cmd(Thrust, 0.f, false), bCancelled, C, 1.f / 60.f);
	}

	/** The It label's Hz prefix shared by the checks inside a timestep loop. */
	FString HzLabel(float Dt)
	{
		return FString::Printf(TEXT("%.0f Hz: "), 1.f / Dt);
	}

END_DEFINE_SPEC(FFlightDriftSpec)

void FFlightDriftSpec::Define()
{
	BeforeEach([this]()
	{
		P = FFlightBodyParams();
		C = FFlightControlParams();
	});

	Describe("Slide and boost", [this]()
	{
		It("slides a full-stick drift onto the slide angle while charging and settling the speed", [this]()
		{
			const double SlipFine = DriftToSlideAngle(1.f / 120.f);
			const double SlipCoarse = DriftToSlideAngle(1.f / 60.f);
			TestTrue(*FString::Printf(TEXT("fine %.4f - coarse %.4f under 2 deg"), SlipFine, SlipCoarse), FMath::Abs(SlipFine - SlipCoarse) < 2.0);
		});

		It("slides to the left as it does to the right", [this]()
		{
			DriftToSlideAngle(1.f / 120.f, -1.f);
			TestTrue(*FString::Printf(TEXT("the nose is left of the path, heading %.4f"), VelHeadingDeg()), VelHeadingDeg() < 0.0);
		});

		It("releases the handbrake into a one-step boost and clears the charge", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				DriftAndRelease(Dt);
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("boost remaining %.5f in (0, 0.6001]"), Drift.BoostRemaining)), Drift.BoostRemaining > 0.f && Drift.BoostRemaining <= 0.6001f);
				TestTrue(*(What + FString::Printf(TEXT("boost power %.4f over 0.6"), Drift.BoostPower)), Drift.BoostPower > 0.6f);
				TestEqual(*(What + TEXT("charge cleared")), Drift.ChargeSeconds, 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestEqual(*(What + TEXT("drift transitions")), Drift.DriftTransitions, 2);
				TestEqual(*(What + TEXT("last boost level")), Drift.BoostPower, static_cast<float>(Drift.LastBoostLevel) / 3.f);
				TestEqual(*(What + TEXT("the mode is over")), Drift.Direction, 0);
			}
		});

		It("boosts to DriftBoostSpeed within half a second while the slip closes", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				DriftAndRelease(Dt, 1.f, false, 3.5f);
				const int32 Steps = FMath::RoundToInt(0.5f / Dt) - 1;
				for (int32 Index = 0; Index < Steps; ++Index)
				{
					Step(Cmd(1.f, 0.f, false), Dt);
				}
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("slip %.4f under 5"), SlipDeg())), SlipDeg() < 5.0);
				TestTrue(*(What + FString::Printf(TEXT("speed %.4f in (239, 240.5]"), SpeedMs())), SpeedMs() > 239.0 && SpeedMs() <= 240.5);
				TestTrue(*(What + FString::Printf(TEXT("boost remaining %.5f still over 0"), Drift.BoostRemaining)), Drift.BoostRemaining > 0.f);
			}
		});

		It("runs the boost's remaining tenth of a second out on time", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				DriftAndRelease(Dt, 1.f, false, 3.5f);
				for (int32 Index = 0; Index < FMath::RoundToInt(0.5f / Dt) - 1; ++Index)
				{
					Step(Cmd(1.f, 0.f, false), Dt);
				}
				for (int32 Index = 0; Index < 12; ++Index)
				{
					Step(Cmd(1.f, 0.f, false), Dt);
				}
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("speed %.4f over 230"), SpeedMs())), SpeedMs() > 230.0);
				TestEqual(*(What + TEXT("boost over")), Drift.BoostRemaining, 0.f);
				TestEqual(*(What + TEXT("power over")), Drift.BoostPower, 0.f);
			}
		});
	});

	Describe("Charge", [this]()
	{
		It("charges with the throttle released and with the stick centred", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				const FString What = HzLabel(Dt);
				Run(0.f, 1.f, true, 0.5f, Dt);
				TestTrue(*(What + TEXT("coasting drifts")), Drift.bDrifting);
				TestTrue(*(What + FString::Printf(TEXT("coast charges half a second, %.4f"), Drift.ChargeSeconds)), FMath::Abs(Drift.ChargeSeconds - 0.5f) < 0.03f);
				Run(1.f, 1.f, true, 1.0f, Dt);
				TestTrue(*(What + FString::Printf(TEXT("thrust charges on to 1.5, %.4f"), Drift.ChargeSeconds)), FMath::Abs(Drift.ChargeSeconds - 1.5f) < 0.03f);
				Run(0.f, 0.f, true, 0.5f, Dt);
				TestTrue(*(What + TEXT("a centred stick keeps the mode")), Drift.bDrifting);
				TestTrue(*(What + FString::Printf(TEXT("and the charge runs on to 2, %.4f"), Drift.ChargeSeconds)), FMath::Abs(Drift.ChargeSeconds - 2.f) < 0.03f);
			}
		});

		It("0.99 s of drift is level 0 and a release grants nothing", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(0.99f);
			TestEqual(TEXT("level"), FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel), 0);
			ReleaseHandbrake();
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("no boost timer"), Drift.BoostRemaining, 0.f);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});

		It("1, 2 and 3 s of drift release into levels 1, 2 and 3", [this]()
		{
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				ResetShip(120.f);
				HoldHandbrake(static_cast<float>(Level));
				ReleaseHandbrake();
				const FString What = FString::Printf(TEXT("level %d: "), Level);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestEqual(*(What + TEXT("last boost level")), Drift.LastBoostLevel, Level);
				TestEqual(*(What + TEXT("boost power")), Drift.BoostPower, static_cast<float>(Level) / 3.f);
				TestEqual(*(What + TEXT("boost timer")), Drift.BoostRemaining, C.DriftBoostSeconds);
				TestEqual(*(What + TEXT("charge cleared")), Drift.ChargeSeconds, 0.f);
			}
		});

		It("10 s of drift holds level 3 with the charge capped at 3 s", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(10.f);
			TestEqual(TEXT("level"), FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel), 3);
			TestEqual(TEXT("charge capped"), Drift.ChargeSeconds, 3.f);
			ReleaseHandbrake();
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 3);
		});

		It("pauses the timer while the grip is lost and keeps what it had", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(0.6f);
			const float Before = Drift.ChargeSeconds;
			Drift.GripLossRemaining = 0.5f;
			HoldHandbrake(0.5f);
			TestTrue(TEXT("still in the mode"), Drift.bDrifting);
			TestEqual(TEXT("timer paused"), Drift.ChargeSeconds, Before);
			Drift.GripLossRemaining = 0.f;
			HoldHandbrake(0.6f);
			ReleaseHandbrake();
			TestEqual(TEXT("last boost level, the charge kept and grown"), Drift.LastBoostLevel, 1);
		});

		It("keeps the drift mode and its charge when the speed falls under DriftMinSpeed", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(0.6f, 1.f, 40.f);
			HoldHandbrake(0.5f, 1.f, C.DriftMinSpeed * 0.25f);
			TestTrue(TEXT("still drifting"), Drift.bDrifting);
			TestTrue(*FString::Printf(TEXT("the charge runs on, %.4f"), Drift.ChargeSeconds), FMath::Abs(Drift.ChargeSeconds - 1.1f) < 0.02f);
		});

		It("a release without throttle at level 3 boosts at level 3", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(3.f);
			ReleaseHandbrake(0.f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 1);
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 3);
			TestEqual(TEXT("boost timer"), Drift.BoostRemaining, C.DriftBoostSeconds);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});

		It("a release under DriftMinSpeed at level 1 still boosts", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(1.f);
			ReleaseHandbrake(1.f, C.DriftMinSpeed * 0.5f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 1);
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 1);
		});

		It("a blocked handbrake at level 3 gives no boost and clears the charge", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(3.f);
			ReleaseHandbrake(1.f, 40.f, /*bCancelled=*/true);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});

		It("charges at the same rate at any speed over DriftMinSpeed and with any stick off centre", [this]()
		{
			float Charged[4] = { 0.f, 0.f, 0.f, 0.f };
			const float Turns[] = { 0.2f, 1.f, 0.2f, 1.f };
			const float Speeds[] = { 20.f, 20.f, 100.f, 100.f };
			for (int32 Index = 0; Index < 4; ++Index)
			{
				ResetShip(120.f);
				HoldHandbrake(1.f, Turns[Index], Speeds[Index]);
				Charged[Index] = Drift.ChargeSeconds;
				TestEqual(*FString::Printf(TEXT("case %d level"), Index), FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel), 1);
			}
			TestTrue(TEXT("same charge"), Charged[0] == Charged[1] && Charged[1] == Charged[2] && Charged[2] == Charged[3]);
		});

		It("honours DriftSecondsPerLevel: 0.5 s per level reaches level 3 at 1.5 s", [this]()
		{
			C.DriftSecondsPerLevel = 0.5f;
			ResetShip(120.f);
			HoldHandbrake(1.5f);
			TestEqual(TEXT("level"), FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel), 3);
			ReleaseHandbrake();
			TestEqual(TEXT("boost power"), Drift.BoostPower, 1.f);
		});

		It("charges nothing on a straight handbrake line and does not drift", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				Run(1.f, 0.f, true, 0.5f, Dt);
				const FString What = HzLabel(Dt);
				TestFalse(*(What + TEXT("straight handbrake is no drift")), Drift.bDrifting);
				TestEqual(*(What + TEXT("charge")), Drift.ChargeSeconds, 0.f);
				TestTrue(*(What + FString::Printf(TEXT("speed %.4f under 115"), SpeedMs())), SpeedMs() < 115.0);
			}
		});
	});

	Describe("Mode", [this]()
	{
		It("enters only with the stick off centre and the speed over DriftMinSpeed", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(0.1f, 0.05f, 40.f);
			TestFalse(TEXT("stick under the entry threshold"), Drift.bDrifting);
			HoldHandbrake(0.1f, 1.f, C.DriftMinSpeed * 0.5f);
			TestFalse(TEXT("too slow"), Drift.bDrifting);
			HoldHandbrake(0.1f, 1.f, 40.f);
			TestTrue(TEXT("off centre and fast enough"), Drift.bDrifting);
			TestEqual(TEXT("one transition"), Drift.DriftTransitions, 1);
			TestTrue(TEXT("bDrifting follows the direction"), Drift.bDrifting == (Drift.Direction != 0));
		});

		It("switches sides without leaving the mode: one transition, the charge runs on", [this]()
		{
			ResetShip(120.f);
			const float Dt = 1.f / 60.f;
			bool bEverOut = false;
			for (int32 Index = 0; Index < 120; ++Index)
			{
				const float Turn = (Index / 30) % 2 == 0 ? 1.f : -1.f;
				FlightControlMath::UpdateDrift(Drift, FVector(40.0, 0.0, 0.0), Cmd(1.f, Turn, true), false, C, Dt);
				bEverOut = bEverOut || !Drift.bDrifting;
			}
			TestFalse(TEXT("never out of the mode"), bEverOut);
			TestEqual(TEXT("one transition"), Drift.DriftTransitions, 1);
			TestEqual(TEXT("the last side"), Drift.Direction, -1);
			TestTrue(*FString::Printf(TEXT("charge %.4f s"), Drift.ChargeSeconds), FMath::Abs(Drift.ChargeSeconds - 2.f) < 0.02f);
		});

		It("ends the mode, the slide and the broken flag with the release", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(0.5f);
			Drift.bSlideBroken = true;
			ReleaseHandbrake();
			TestEqual(TEXT("direction"), Drift.Direction, 0);
			TestEqual(TEXT("slide"), Drift.Slide, 0.f);
			TestEqual(TEXT("slide rate"), Drift.SlideRate, 0.f);
			TestEqual(TEXT("slide acceleration"), Drift.SlideAccel, 0.f);
			TestFalse(TEXT("broken flag"), Drift.bSlideBroken);
			TestFalse(TEXT("drifting"), Drift.bDrifting);
		});
	});

	Describe("Path", [this]()
	{
		It("keeps the slide and keeps turning with the stick centred, the charge growing", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				Run(1.f, 1.f, true, 1.5f, Dt);
				const double Heading0 = VelHeadingDeg();
				const float Charge0 = Drift.ChargeSeconds;
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("mid-drift slip %.4f sane"), SlipDeg())), FMath::Abs(SlipDeg() - C.DriftAngleDeg) < 5.0);
				Run(1.f, 0.f, true, 0.5f, Dt);
				const double Turned = FMath::FindDeltaAngleDegrees(Heading0, VelHeadingDeg());
				TestTrue(*(What + FString::Printf(TEXT("the path kept turning, %.4f deg in 0.5 s"), Turned)), Turned > 15.0);
				TestTrue(*(What + FString::Printf(TEXT("slip %.4f still on the slide angle"), SlipDeg())), FMath::Abs(SlipDeg() - C.DriftAngleDeg) < 5.0);
				TestTrue(*(What + FString::Printf(TEXT("charge %.4f grew from %.4f"), Drift.ChargeSeconds, Charge0)), Drift.ChargeSeconds > Charge0 + 0.45f);
			}
		});

		It("turns the path at the neutral arc centred, the tight arc toward and the wide arc half against", [this]()
		{
			struct FCase
			{
				float Turn;
				double RateDeg;
			};
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				for (const FCase& Case : { FCase{ 0.f, 35.0 }, FCase{ 1.f, 60.0 }, FCase{ -0.5f, 15.0 } })
				{
					ResetShip(120.f);
					Run(1.f, 1.f, true, 1.5f, Dt);
					const double Heading0 = VelHeadingDeg();
					Run(1.f, Case.Turn, true, 1.f, Dt);
					const double Rate = FMath::FindDeltaAngleDegrees(Heading0, VelHeadingDeg());
					TestTrue(*(HzLabel(Dt) + FString::Printf(TEXT("stick %.1f turns the path %.4f deg/s, expected %.0f"), Case.Turn, Rate, Case.RateDeg)), FMath::Abs(Rate - Case.RateDeg) < 0.5);
				}
			}
		});
	});

	Describe("Release", [this]()
	{
		It("releasing the handbrake without throttle boosts as well", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				DriftAndRelease(Dt, 0.f);
				const FString What = HzLabel(Dt);
				TestTrue(*(What + TEXT("boost timer running")), Drift.BoostRemaining > 0.f);
				TestTrue(*(What + TEXT("boost power")), Drift.BoostPower > 0.f);
				TestEqual(*(What + TEXT("charge dropped")), Drift.ChargeSeconds, 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
			}
		});

		It("releases after the speed fell under DriftMinSpeed with a boost", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				C.DriftHoldSpeed = 5.f;
				C.DriftMaxSpeed = 5.f;
				ResetShip(30.f);
				Run(0.f, 1.f, true, 3.5f, Dt);
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("slowed under DriftMinSpeed, speed %.4f"), SpeedMs())), SpeedMs() < C.DriftMinSpeed);
				TestTrue(*(What + TEXT("still in the mode")), Drift.bDrifting);
				TestTrue(*(What + FString::Printf(TEXT("charge survived the slow-down, %.4f"), Drift.ChargeSeconds)), Drift.ChargeSeconds > 3.f - 0.01f);
				Step(Cmd(1.f, 0.f, false), Dt);
				TestTrue(*(What + TEXT("boost timer running")), Drift.BoostRemaining > 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestEqual(*(What + TEXT("level 3")), Drift.LastBoostLevel, 3);
				TestEqual(*(What + TEXT("charge cleared")), Drift.ChargeSeconds, 0.f);
			}
		});

		It("a cancelled release throws the charge away and gives no boost", [this]()
		{
			DriftAndRelease(1.f / 120.f, 1.f, /*bCancelled=*/true);
			TestEqual(TEXT("no boost timer"), Drift.BoostRemaining, 0.f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("charge dropped"), Drift.ChargeSeconds, 0.f);
			TestFalse(TEXT("no longer drifting"), Drift.bDrifting);
		});
	});

	Describe("Without throttle", [this]()
	{
		It("charges with the throttle released", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(1.f, 1.f, 40.f, 0.f);
			TestTrue(*FString::Printf(TEXT("charge %.4f s"), Drift.ChargeSeconds), FMath::Abs(Drift.ChargeSeconds - 1.f) < 0.02f);
		});

		It("releases at levels 1, 2 and 3 into the boost of that level without throttle", [this]()
		{
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				ResetShip(120.f);
				HoldHandbrake(static_cast<float>(Level), 1.f, 40.f, 0.f);
				ReleaseHandbrake(0.f);
				const FString What = FString::Printf(TEXT("level %d: "), Level);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestEqual(*(What + TEXT("last boost level")), Drift.LastBoostLevel, Level);
				TestEqual(*(What + TEXT("boost power")), Drift.BoostPower, static_cast<float>(Level) / 3.f);
			}
		});

		It("releases at level 0 into no boost, with or without throttle", [this]()
		{
			for (const float Thrust : { 0.f, 1.f })
			{
				ResetShip(120.f);
				HoldHandbrake(0.5f, 1.f, 40.f, 0.f);
				ReleaseHandbrake(Thrust);
				TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
				TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
			}
		});

		It("gives no boost to a cancelled release at level 3", [this]()
		{
			ResetShip(120.f);
			HoldHandbrake(3.f, 1.f, 40.f, 0.f);
			ReleaseHandbrake(0.f, 40.f, /*bCancelled=*/true);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});
	});

	Describe("General flight", [this]()
	{
		It("thrusts along the nose, not along the noise, from a near-rest velocity with the handbrake held", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(0.f);
				// Residual speed from contact jitter or a stop's rounding: under the file's rest threshold, so the slip
				// and every turn already treat it as rest, and the thrust must too.
				V = FVector(1e-6, 1e-6, 0.0);
				Run(1.f, 0.f, true, 1.0f, Dt);
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("accelerating, speed %.4f"), SpeedMs())), SpeedMs() > 1.0);
				TestTrue(*(What + FString::Printf(TEXT("heading %.5f along the nose"), VelHeadingDeg())), FMath::Abs(VelHeadingDeg()) < 1.0);
				TestTrue(*(What + FString::Printf(TEXT("slip %.5f under 1"), SlipDeg())), SlipDeg() < 1.0);
			}
		});

		It("keeps the speed through a full-thrust turn", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				double MinSpeed = 1e9;
				const int32 Steps = FMath::RoundToInt(3.0f / Dt);
				for (int32 Index = 0; Index < Steps; ++Index)
				{
					Step(Cmd(1.f, 1.f, false), Dt);
					MinSpeed = FMath::Min(MinSpeed, SpeedMs());
				}
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("min speed %.4f no lower than 119.9"), MinSpeed)), MinSpeed >= 119.9);
				TestTrue(*(What + FString::Printf(TEXT("slip %.4f under 10"), SlipDeg())), SlipDeg() < 10.0);
			}
		});
	});
}

#endif
