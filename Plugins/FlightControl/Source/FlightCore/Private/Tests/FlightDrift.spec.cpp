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

	/** One physics step the way AsyncPhysicsTickActor flies it: forces from the pre-step state, then integrate. */
	void Step(const FFlightCommand& Command, float Dt, bool bCancelled = false)
	{
		const FVector Alpha = FlightControlMath::AngularAccelWorld(Q, W, Command, C);
		const FVector Accel = FlightControlMath::LinearAccelWorld(Drift, Q, V * FlightCoreMath::CmPerMeter, Command, bCancelled, C, Dt);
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

	/** A1's 2.5 s of drift at Dt, flown fresh from TopSpeed, with its thresholds checked; returns the slip seen. */
	double SlideToNear90(float Dt)
	{
		ResetShip(120.f);
		Run(1.f, 1.f, true, 2.5f, Dt);
		const double Slip = SlipDeg();
		const double SlipTop = Dt > 0.0125f ? 92.0 : 91.0;
		const FString What = FString::Printf(TEXT("%.0f Hz: "), 1.f / Dt);
		// Past a right angle (V . Nose < 0) is the premise of the release tests: the release step then takes the
		// backward split, which a slide that topped out under 90 deg would never exercise.
		TestTrue(*(What + FString::Printf(TEXT("slip %.4f in (90, %.0f]"), Slip, SlipTop)), Slip > 90.0 && Slip <= SlipTop);
		TestTrue(*(What + TEXT("drifting")), Drift.bDrifting);
		TestTrue(*(What + FString::Printf(TEXT("charge %.4f s over 1.5"), Drift.ChargeSeconds)), Drift.ChargeSeconds > 1.5f);
		TestTrue(*(What + FString::Printf(TEXT("speed %.4f in (70, 80.5]"), SpeedMs())), SpeedMs() > 70.0 && SpeedMs() <= 80.5);
		return Slip;
	}

	/** A's SlideSeconds of drift at Dt (3.5 s reaches level 3), then one release step with the thrust held (or without, per Thrust). */
	void SlideAndRelease(float Dt, float ReleaseThrust = 1.f, bool bCancelled = false, float SlideSeconds = 2.5f)
	{
		ResetShip(120.f);
		Run(1.f, 1.f, true, SlideSeconds, Dt);
		Step(Cmd(ReleaseThrust, 0.f, false), Dt, bCancelled);
	}

	/** Holds the handbrake for Seconds in 1/60 s steps of UpdateDrift alone, at a fixed slip (deg) and speed (m/s) against a +X nose. */
	void HoldDrift(float Seconds, float SlipDegrees = 45.f, float SpeedMsValue = 40.f, float Thrust = 1.f)
	{
		const double SlipRadians = FMath::DegreesToRadians(static_cast<double>(SlipDegrees));
		const FVector Velocity = FVector(FMath::Cos(SlipRadians), FMath::Sin(SlipRadians), 0.0) * SpeedMsValue;
		const float Dt = 1.f / 60.f;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			FlightControlMath::UpdateDrift(Drift, Velocity, FVector::ForwardVector, Cmd(Thrust, 0.f, true), false, C, Dt);
		}
	}

	/** One step with the handbrake released, at a speed along the nose. */
	void ReleaseHandbrake(float Thrust = 1.f, float SpeedMsValue = 40.f, bool bCancelled = false)
	{
		FlightControlMath::UpdateDrift(Drift, FVector(SpeedMsValue, 0.0, 0.0), FVector::ForwardVector, Cmd(Thrust, 0.f, false), bCancelled, C, 1.f / 60.f);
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
		It("slides a full-thrust turn onto ~90 deg of slip while charging and capping the speed", [this]()
		{
			const double SlipFine = SlideToNear90(1.f / 120.f);
			const double SlipCoarse = SlideToNear90(1.f / 60.f);
			TestTrue(*FString::Printf(TEXT("fine %.4f - coarse %.4f under 2 deg"), SlipFine, SlipCoarse), FMath::Abs(SlipFine - SlipCoarse) < 2.0);
		});

		It("releases the handbrake into a one-step boost and clears the charge", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				SlideAndRelease(Dt);
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("boost remaining %.5f in (0, 0.6001]"), Drift.BoostRemaining)), Drift.BoostRemaining > 0.f && Drift.BoostRemaining <= 0.6001f);
				TestTrue(*(What + FString::Printf(TEXT("boost power %.4f over 0.6"), Drift.BoostPower)), Drift.BoostPower > 0.6f);
				TestEqual(*(What + TEXT("charge cleared")), Drift.ChargeSeconds, 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestEqual(*(What + TEXT("drift transitions")), Drift.DriftTransitions, 2);
				TestEqual(*(What + TEXT("last boost level")), Drift.BoostPower, static_cast<float>(Drift.LastBoostLevel) / 3.f);
			}
		});

		It("boosts to DriftBoostSpeed within half a second while the slip closes", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				SlideAndRelease(Dt, 1.f, false, 3.5f);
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
				SlideAndRelease(Dt, 1.f, false, 3.5f);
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
		It("charges only while thrusting and holds the charge without thrust", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				const FString What = HzLabel(Dt);
				Run(0.f, 1.f, true, 0.5f, Dt);
				TestTrue(*(What + TEXT("coasting still drifts")), Drift.bDrifting);
				TestEqual(*(What + TEXT("coast charges nothing")), Drift.ChargeSeconds, 0.f);
				Run(1.f, 1.f, true, 1.0f, Dt);
				TestTrue(*(What + FString::Printf(TEXT("thrust charges one second, %.4f"), Drift.ChargeSeconds)), FMath::Abs(Drift.ChargeSeconds - 1.f) < 0.03f);
				const float Charged = Drift.ChargeSeconds;
				Run(0.f, 0.f, true, 0.5f, Dt);
				TestTrue(*(What + TEXT("still drifting")), Drift.bDrifting);
				TestTrue(*(What + FString::Printf(TEXT("charge held, %.6f against %.6f"), Drift.ChargeSeconds, Charged)), FMath::Abs(Drift.ChargeSeconds - Charged) <= 1e-5f);
			}
		});

		It("0.99 s of drift is level 0 and a release grants nothing", [this]()
		{
			ResetShip(120.f);
			HoldDrift(0.99f);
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
				HoldDrift(static_cast<float>(Level));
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
			HoldDrift(10.f);
			TestEqual(TEXT("level"), FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel), 3);
			TestEqual(TEXT("charge capped"), Drift.ChargeSeconds, 3.f);
			ReleaseHandbrake();
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 3);
		});

		It("pauses the timer while the slip is under DriftMinSlip with the handbrake held", [this]()
		{
			ResetShip(120.f);
			HoldDrift(0.6f);
			const float Before = Drift.ChargeSeconds;
			HoldDrift(0.5f, 2.f);
			TestFalse(TEXT("not drifting in the straight"), Drift.bDrifting);
			TestEqual(TEXT("timer paused"), Drift.ChargeSeconds, Before);
			HoldDrift(0.6f);
			ReleaseHandbrake();
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 1);
		});

		It("pauses the timer while the thrust is released", [this]()
		{
			ResetShip(120.f);
			HoldDrift(0.6f);
			HoldDrift(0.5f, 45.f, 40.f, 0.f);
			TestTrue(TEXT("still drifting"), Drift.bDrifting);
			TestTrue(TEXT("timer paused"), FMath::Abs(Drift.ChargeSeconds - 0.6f) < 0.02f);
		});

		It("a release without thrust at level 3 boosts nothing and clears the charge", [this]()
		{
			ResetShip(120.f);
			HoldDrift(3.f);
			ReleaseHandbrake(0.f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("no boost timer"), Drift.BoostRemaining, 0.f);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});

		It("a release under DriftMinSpeed at level 1 still boosts", [this]()
		{
			ResetShip(120.f);
			HoldDrift(1.f);
			ReleaseHandbrake(1.f, C.DriftMinSpeed * 0.5f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 1);
			TestEqual(TEXT("last boost level"), Drift.LastBoostLevel, 1);
		});

		It("a blocked handbrake at level 3 gives no boost and clears the charge", [this]()
		{
			ResetShip(120.f);
			HoldDrift(3.f);
			ReleaseHandbrake(1.f, 40.f, /*bCancelled=*/true);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("charge cleared"), Drift.ChargeSeconds, 0.f);
		});

		It("charges at the same rate at 20 and 80 deg of slip and at any speed", [this]()
		{
			float Charged[2] = { 0.f, 0.f };
			int32 Levels[2] = { 0, 0 };
			const float Slips[] = { 20.f, 80.f };
			const float Speeds[] = { 20.f, 100.f };
			for (int32 Index = 0; Index < 2; ++Index)
			{
				ResetShip(120.f);
				HoldDrift(1.f, Slips[Index], Speeds[Index]);
				Charged[Index] = Drift.ChargeSeconds;
				Levels[Index] = FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel);
			}
			TestEqual(TEXT("20 deg level"), Levels[0], 1);
			TestEqual(TEXT("80 deg level"), Levels[1], 1);
			TestEqual(TEXT("same charge"), Charged[0], Charged[1]);
		});

		It("honours DriftSecondsPerLevel: 0.5 s per level reaches level 3 at 1.5 s", [this]()
		{
			C.DriftSecondsPerLevel = 0.5f;
			ResetShip(120.f);
			HoldDrift(1.5f);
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

	Describe("Path", [this]()
	{
		It("locks the path with the stick centred while the slip and the charge keep growing", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				Run(1.f, 1.f, true, 1.5f, Dt);
				const double Heading0 = VelHeadingDeg();
				const double Slip0 = SlipDeg();
				const float Charge0 = Drift.ChargeSeconds;
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("mid-drift slip %.4f sane"), Slip0)), Slip0 > 45.0 && Slip0 < 70.0);
				Run(1.f, 0.f, true, 0.5f, Dt);
				TestTrue(*(What + FString::Printf(TEXT("path locked, heading moved %.5f"), FMath::Abs(VelHeadingDeg() - Heading0))), FMath::Abs(VelHeadingDeg() - Heading0) < 5.0);
				TestTrue(*(What + FString::Printf(TEXT("slip %.4f not under %.4f"), SlipDeg(), Slip0)), SlipDeg() >= Slip0);
				TestTrue(*(What + FString::Printf(TEXT("charge %.4f not under %.4f"), Drift.ChargeSeconds, Charge0)), Drift.ChargeSeconds >= Charge0);
			}
		});

		It("arcs twice as wide at full stick as at half", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				double FullHeading = 0.0;
				double HalfHeading = 0.0;
				double FullSlip = 0.0;
				double HalfSlip = 0.0;
				for (const float Turn : { 1.f, 0.5f })
				{
					ResetShip(120.f);
					Run(1.f, Turn, true, 0.5f, Dt);
					if (Turn > 0.75f)
					{
						FullHeading = VelHeadingDeg();
						FullSlip = SlipDeg();
					}
					else
					{
						HalfHeading = VelHeadingDeg();
						HalfSlip = SlipDeg();
					}
				}
				const FString What = HzLabel(Dt);
				TestTrue(*(What + FString::Printf(TEXT("full %.4f more than 1.5 x half %.4f"), FullHeading, HalfHeading)), FMath::Abs(FullHeading) > 1.5 * FMath::Abs(HalfHeading));
				TestTrue(*(What + FString::Printf(TEXT("slip %.4f over half's %.4f"), FullSlip, HalfSlip)), FullSlip > HalfSlip);
			}
		});
	});

	Describe("Release", [this]()
	{
		It("releasing the handbrake without thrust boosts nothing", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				SlideAndRelease(Dt, 0.f);
				const FString What = HzLabel(Dt);
				TestEqual(*(What + TEXT("no boost timer")), Drift.BoostRemaining, 0.f);
				TestEqual(*(What + TEXT("no boost power")), Drift.BoostPower, 0.f);
				TestEqual(*(What + TEXT("charge dropped")), Drift.ChargeSeconds, 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 0);
				Run(1.f, 0.f, false, 0.5f, Dt);
				TestEqual(*(What + TEXT("still no boost count")), Drift.BoostCount, 0);
				TestEqual(*(What + TEXT("still no boost timer")), Drift.BoostRemaining, 0.f);
			}
		});

		It("releases below DriftMinSpeed with a boost", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				ResetShip(120.f);
				Run(1.f, 1.f, true, 2.5f, Dt);
				const FString What = HzLabel(Dt);
				const FFlightCommand Coast = Cmd(0.f, 0.f, true);
				int32 Guard = FMath::RoundToInt(5.0f / Dt);
				while (SpeedMs() >= 14.4 && Guard-- > 0)
				{
					Step(Coast, Dt);
				}
				TestTrue(*(What + FString::Printf(TEXT("coasted under 14.4, speed %.4f"), SpeedMs())), SpeedMs() < 14.4);
				TestTrue(*(What + FString::Printf(TEXT("charge survived the coast, %.4f"), Drift.ChargeSeconds)), Drift.ChargeSeconds > 1.5f);
				Step(Cmd(1.f, 0.f, false), Dt);
				TestTrue(*(What + TEXT("boost timer running")), Drift.BoostRemaining > 0.f);
				TestEqual(*(What + TEXT("boost count")), Drift.BoostCount, 1);
				TestTrue(*(What + TEXT("level 2 or 3")), Drift.LastBoostLevel >= 2);
				TestEqual(*(What + TEXT("charge cleared")), Drift.ChargeSeconds, 0.f);
			}
		});

		It("a cancelled release throws the charge away and gives no boost", [this]()
		{
			SlideAndRelease(1.f / 120.f, 1.f, /*bCancelled=*/true);
			TestEqual(TEXT("no boost timer"), Drift.BoostRemaining, 0.f);
			TestEqual(TEXT("boost count"), Drift.BoostCount, 0);
			TestEqual(TEXT("charge dropped"), Drift.ChargeSeconds, 0.f);
			TestFalse(TEXT("no longer drifting"), Drift.bDrifting);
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
