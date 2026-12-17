#include "Misc/AutomationTest.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightDriftMode.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDriftClosedLoopSpec, "FlightControl.Core.FlightDriftClosedLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightControlParams C;
	FQuat Q = FQuat::Identity;
	FVector W = FVector::ZeroVector;
	FVector V = FVector::ZeroVector;
	FFlightDriftState Drift;

	/** The game's speeds: SKKBShipTuning.cpp. */
	static FFlightControlParams GameParams()
	{
		FFlightControlParams Out;
		Out.TopSpeed = 60.f;
		Out.AfterburnerMultiplier = 100.f / 60.f;
		Out.DriftMinSpeed = 8.f;
		Out.DriftHoldSpeed = 30.f;
		Out.DriftMaxSpeed = 40.f;
		Out.DriftBoostAccel = 180.f;
		Out.DriftBoostSpeed = 120.f;
		return Out;
	}

	/** The drift button held with the stick at Turn; the pitch stick centred (level-off on) unless a Pitch is given. */
	static FFlightCommand Held(float Turn, float Thrust = 0.f, float Pitch = 0.f, bool bAutoLevel = true)
	{
		FFlightCommand Out;
		Out.Turn = Turn;
		Out.Thrust = Thrust;
		Out.Pitch = Pitch;
		Out.bHandbrake = true;
		Out.bAutoLevel = bAutoLevel;
		return Out;
	}

	void Launch(const FVector& VelocityMs, const FQuat& Attitude = FQuat::Identity)
	{
		Q = Attitude;
		W = FVector::ZeroVector;
		V = VelocityMs;
		Drift = FFlightDriftState();
	}

	/** One physics step the way AsyncPhysicsTickActor flies it: the law first, then the rotation from its stepped state, then integrate. */
	void Step(const FFlightCommand& Command, float Dt)
	{
		const FVector Accel = FlightControlMath::LinearAccelWorld(Drift, Q, V * FlightCoreMath::CmPerMeter, Command, false, C, Dt);
		const FVector Alpha = FlightControlMath::AngularAccelWorld(Q, W, Command, C, Drift, V);
		W += Alpha * Dt;
		Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
		V += Accel / FlightCoreMath::CmPerMeter * Dt;
	}

	/** Flies Seconds at Dt; Observe sees the time after each step. */
	void Fly(double Seconds, float Dt, TFunctionRef<FFlightCommand(double Time)> CommandAt, TFunctionRef<void(double Time)> Observe)
	{
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Step(CommandAt(Index * Dt), Dt);
			Observe((Index + 1) * Dt);
		}
	}

	/** The horizontal angle from the path to the nose, deg: + = the nose is right of the path. */
	double SlipDeg() const
	{
		return FlightDriftMode::SignedSlipDeg(V, Q.GetForwardVector());
	}

	double YawRateDeg() const
	{
		return FMath::RadiansToDegrees(W.Z);
	}

	double PathHeadingDeg() const
	{
		return FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
	}

	double Elevation(const FVector& Direction) const
	{
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Direction.GetSafeNormal().Z, -1.0, 1.0)));
	}

	bool IsFinite() const
	{
		return !V.ContainsNaN() && !W.ContainsNaN() && !Q.ContainsNaN();
	}

	int32 Level() const
	{
		return FlightDriftCharge::Level(Drift.ChargeSeconds, C.DriftSecondsPerLevel);
	}

	FString HzLabel(float Dt) const
	{
		return FString::Printf(TEXT("%.0f Hz: "), 1.f / Dt);
	}

END_DEFINE_SPEC(FFlightDriftClosedLoopSpec)

void FFlightDriftClosedLoopSpec::Define()
{
	BeforeEach([this]()
	{
		C = GameParams();
	});

	Describe("Steady drift", [this]()
	{
		It("holds the slide angle and keeps turning with the stick centred for 5 s", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				Launch(FVector(40.0, 0.0, 0.0));
				double MaxSlipError = 0.0;
				double MaxYawRate = 0.0;
				int32 StepsNotTurning = 0;
				double PreviousHeading = PathHeadingDeg();
				Fly(5.6, Dt, [](double Time) { return Held(Time < 0.6 ? 1.f : 0.f); }, [&](double Time)
				{
					const double Heading = PathHeadingDeg();
					if (Time > 1.2)
					{
						MaxSlipError = FMath::Max(MaxSlipError, FMath::Abs(SlipDeg() - C.DriftAngleDeg));
						StepsNotTurning += FMath::FindDeltaAngleDegrees(PreviousHeading, Heading) > 0.0 ? 0 : 1;
					}
					MaxYawRate = FMath::Max(MaxYawRate, FMath::Abs(YawRateDeg()));
					PreviousHeading = Heading;
				});
				AddInfo(HzLabel(Dt) + FString::Printf(TEXT("centred 5 s: max slip error %.2f deg, max yaw rate %.1f deg/s, speed %.2f, charge %.2f"), MaxSlipError, MaxYawRate, V.Size(), Drift.ChargeSeconds));
				TestTrue(*(HzLabel(Dt) + FString::Printf(TEXT("slip within 5 deg of %.0f, worst error %.2f"), C.DriftAngleDeg, MaxSlipError)), MaxSlipError < 5.0);
				TestEqual(*(HzLabel(Dt) + TEXT("steps in which the heading did not turn")), StepsNotTurning, 0);
			}
		});

		It("holds the slide angle at the tight rate with the stick held for 5 s", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				Launch(FVector(40.0, 0.0, 0.0));
				double MaxSlipError = 0.0;
				double HeadingAt3 = 0.0;
				const int32 StepsTo3 = FMath::RoundToInt(3.0 / Dt);
				int32 StepCount = 0;
				Fly(5.0, Dt, [](double) { return Held(1.f); }, [&](double Time)
				{
					++StepCount;
					if (Time > 1.2)
					{
						MaxSlipError = FMath::Max(MaxSlipError, FMath::Abs(SlipDeg() - C.DriftAngleDeg));
					}
					if (StepCount == StepsTo3)
					{
						HeadingAt3 = PathHeadingDeg();
					}
				});
				const double Rate = FMath::FindDeltaAngleDegrees(HeadingAt3, PathHeadingDeg()) / 2.0;
				AddInfo(HzLabel(Dt) + FString::Printf(TEXT("held 5 s: max slip error %.2f deg, path rate %.2f deg/s"), MaxSlipError, Rate));
				TestTrue(*(HzLabel(Dt) + FString::Printf(TEXT("slip within 5 deg of %.0f, worst error %.2f"), C.DriftAngleDeg, MaxSlipError)), MaxSlipError < 5.0);
				TestTrue(*(HzLabel(Dt) + FString::Printf(TEXT("path turns at the tight rate, %.3f deg/s"), Rate)), FMath::Abs(Rate - C.DriftArcRateTight) < 1.0);
			}
		});

		It("keeps the drift on through a switch every 0.3 to 0.8 s for 5 s, with the airflow side always right", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				for (const double Period : { 0.3, 0.4, 0.5, 0.6, 0.7, 0.8 })
				{
					Launch(FVector(40.0, 0.0, 0.0));
					int32 StepsOut = 0;
					int32 StepsWrongSide = 0;
					double MaxYawRate = 0.0;
					Fly(5.0, Dt, [Period](double Time) { return Held(static_cast<int32>(Time / Period) % 2 == 0 ? 1.f : -1.f); }, [&](double)
					{
						StepsOut += Drift.bDrifting ? 0 : 1;
						StepsWrongSide += (Drift.Slide * SlipDeg() < 0.0 && FMath::Abs(SlipDeg()) > 3.0) ? 1 : 0;
						MaxYawRate = FMath::Max(MaxYawRate, FMath::Abs(YawRateDeg()));
					});
					const FString What = HzLabel(Dt) + FString::Printf(TEXT("every %.1f s: "), Period);
					AddInfo(What + FString::Printf(TEXT("steps out %d, wrong side %d, transitions %d, level %d, max yaw rate %.1f deg/s"), StepsOut, StepsWrongSide, Drift.DriftTransitions, Level(), MaxYawRate));
					TestEqual(*(What + TEXT("steps out of the drift")), StepsOut, 0);
					TestEqual(*(What + TEXT("one transition")), Drift.DriftTransitions, 1);
					TestEqual(*(What + TEXT("level")), Level(), 3);
					TestEqual(*(What + TEXT("steps with the slide against the slip")), StepsWrongSide, 0);
				}
			}
		});
	});

	Describe("Speed", [this]()
	{
		It("settles at DriftHoldSpeed and reaches level 3 with the button alone from 60, 40 and 10 m/s", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				for (const double StartMs : { 60.0, 40.0, 10.0 })
				{
					Launch(FVector(StartMs, 0.0, 0.0));
					Fly(4.0, Dt, [](double) { return Held(1.f); }, [](double) {});
					const FString What = HzLabel(Dt) + FString::Printf(TEXT("from %.0f m/s: "), StartMs);
					AddInfo(What + FString::Printf(TEXT("speed %.3f, charge %.2f"), V.Size(), Drift.ChargeSeconds));
					TestTrue(*(What + FString::Printf(TEXT("speed %.3f settled on %.0f"), V.Size(), C.DriftHoldSpeed)), FMath::Abs(V.Size() - C.DriftHoldSpeed) < 0.5);
					TestEqual(*(What + TEXT("level")), Level(), 3);
				}
			}
		});

		It("enters the drift from a standstill with the button and the stick", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				Launch(FVector::ZeroVector);
				double EnteredAt = -1.0;
				Fly(3.0, Dt, [](double) { return Held(1.f); }, [&](double Time)
				{
					if (EnteredAt < 0.0 && Drift.bDrifting)
					{
						EnteredAt = Time;
					}
				});
				const FString What = HzLabel(Dt);
				AddInfo(What + FString::Printf(TEXT("standstill: entered at %.2f s, speed %.2f, slip %.2f"), EnteredAt, V.Size(), SlipDeg()));
				TestTrue(*(What + FString::Printf(TEXT("entered within a second, at %.3f"), EnteredAt)), EnteredAt > 0.0 && EnteredAt < 1.0);
				TestTrue(*(What + FString::Printf(TEXT("slip %.3f on the slide angle after 3 s"), SlipDeg())), FMath::Abs(SlipDeg() - C.DriftAngleDeg) < 5.0);
				TestTrue(*(What + FString::Printf(TEXT("speed %.3f settled on %.0f"), V.Size(), C.DriftHoldSpeed)), FMath::Abs(V.Size() - C.DriftHoldSpeed) < 0.5);
			}
		});
	});

	Describe("Knock", [this]()
	{
		It("forms the slide again within 1.5 s of a reversed velocity, the charge paused and kept, the nose never over 200 deg/s", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				Launch(FVector(40.0, 0.0, 0.0));
				const double KnockSeconds = 1.0;
				const int32 KnockStep = FMath::RoundToInt(KnockSeconds / Dt);
				float ChargeAtKnock = 0.f;
				float ChargeDuringLoss = 0.f;
				double RecoveredAt = -1.0;
				double MaxYawRate = 0.0;
				bool bBrokenSeen = false;
				const FFlightCommand Command = Held(1.f);
				const int32 Steps = FMath::RoundToInt(3.5 / Dt);
				for (int32 Index = 0; Index < Steps; ++Index)
				{
					if (Index == KnockStep)
					{
						V = -V.GetSafeNormal() * 5.0;
						Drift.GripLossRemaining = C.ContactGripLossSeconds;
						ChargeAtKnock = Drift.ChargeSeconds;
					}
					Step(Command, Dt);
					const double SinceKnock = (Index - KnockStep + 1) * Dt;
					MaxYawRate = FMath::Max(MaxYawRate, FMath::Abs(YawRateDeg()));
					bBrokenSeen = bBrokenSeen || Drift.bSlideBroken;
					if (Index >= KnockStep && SinceKnock < C.ContactGripLossSeconds - Dt)
					{
						ChargeDuringLoss = Drift.ChargeSeconds;
					}
					const double SlideError = FMath::Abs(Drift.Slide * C.DriftAngleDeg - SlipDeg());
					if (Index >= KnockStep && RecoveredAt < 0.0 && !Drift.bSlideBroken && SlideError < 5.0)
					{
						RecoveredAt = SinceKnock;
					}
				}
				const FString What = HzLabel(Dt);
				AddInfo(What + FString::Printf(TEXT("knock: recovered %.3f s after, max yaw rate %.1f deg/s, charge %.3f at the knock and %.3f during the loss, %.3f at the end"), RecoveredAt, MaxYawRate, ChargeAtKnock, ChargeDuringLoss, Drift.ChargeSeconds));
				TestTrue(*(What + TEXT("the slide was broken")), bBrokenSeen);
				TestTrue(*(What + FString::Printf(TEXT("back on the commanded slide %.3f s after the knock"), RecoveredAt)), RecoveredAt > 0.0 && RecoveredAt < 1.5);
				TestTrue(*(What + FString::Printf(TEXT("the slide is formed again, slip %.3f"), SlipDeg())), !Drift.bSlideBroken && FMath::Abs(SlipDeg() - C.DriftAngleDeg) < 5.0);
				TestEqual(*(What + TEXT("charge paused during the grip loss")), ChargeDuringLoss, ChargeAtKnock);
				TestTrue(*(What + TEXT("charge kept and growing")), Drift.ChargeSeconds > ChargeAtKnock + 0.9f);
				TestTrue(*(What + FString::Printf(TEXT("nose yaw rate %.1f never over 200"), MaxYawRate)), MaxYawRate <= 200.0);
			}
		});
	});

	Describe("Pitch", [this]()
	{
		It("keeps the horizontal slide and lets the velocity follow the nose with the nose held up or down to 60 deg", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				for (const float PitchSign : { 1.f, -1.f })
				{
					Launch(FVector(40.0, 0.0, 0.0));
					bool bAllFinite = true;
					float PitchDeg = 0.f;
					float RollDeg = 0.f;
					double MaxSlipError = 0.0;
					Fly(8.0, Dt, [&](double)
					{
						// The stick eases off as the nose nears 60 deg, so it settles there instead of running into MaxPitch.
						FlightCoreMath::PitchRollDeg(Q, PitchDeg, RollDeg);
						return Held(1.f, 0.f, FMath::Clamp((60.f * PitchSign - PitchDeg) / 8.f, -1.f, 1.f), false);
					}, [&](double Time)
					{
						bAllFinite = bAllFinite && IsFinite();
						if (Time > 6.0)
						{
							MaxSlipError = FMath::Max(MaxSlipError, FMath::Abs(SlipDeg() - C.DriftAngleDeg));
						}
					});
					FlightCoreMath::PitchRollDeg(Q, PitchDeg, RollDeg);
					const double VelocityElevation = Elevation(V);
					const double NoseElevation = Elevation(Q.GetForwardVector());
					const FString What = HzLabel(Dt) + FString::Printf(TEXT("pitch sign %.0f: "), PitchSign);
					AddInfo(What + FString::Printf(TEXT("nose pitch %.1f, nose elevation %.1f, velocity elevation %.1f, worst slip error %.2f, speed %.2f"), PitchDeg, NoseElevation, VelocityElevation, MaxSlipError, V.Size()));
					TestTrue(*(What + TEXT("no NaN")), bAllFinite);
					TestTrue(*(What + FString::Printf(TEXT("nose held near 60, pitch %.1f"), PitchDeg)), FMath::Abs(PitchDeg) > 55.f && FMath::Abs(PitchDeg) < 65.f);
					TestTrue(*(What + FString::Printf(TEXT("horizontal slip within 8 deg of %.0f, worst error %.2f"), C.DriftAngleDeg, MaxSlipError)), MaxSlipError < 8.0);
					TestTrue(*(What + FString::Printf(TEXT("velocity elevation %.2f follows the nose's %.2f"), VelocityElevation, NoseElevation)), FMath::Abs(VelocityElevation - NoseElevation) < 5.0);
				}
			}
		});
	});

	Describe("Symmetry", [this]()
	{
		It("flies the mirrored path for the mirrored input", [this]()
		{
			for (const float Dt : { 1.f / 120.f, 1.f / 60.f })
			{
				const auto Pattern = [](double Time)
				{
					return Time < 1.0 ? 1.f : Time < 1.6 ? -1.f : Time < 2.4 ? 0.3f : Time < 3.0 ? -0.8f : 0.f;
				};
				TArray<FVector> Right;
				TArray<FVector> Left;
				TArray<FVector> RightRates;
				TArray<FVector> LeftRates;
				const int32 SampleEvery = FMath::RoundToInt(0.25 / Dt);
				for (const float Mirror : { 1.f, -1.f })
				{
					Launch(FVector(40.0, 0.0, 0.0));
					int32 StepCount = 0;
					Fly(4.0, Dt, [&](double Time) { return Held(Mirror * Pattern(Time), 0.5f); }, [&](double)
					{
						if (++StepCount % SampleEvery == 0)
						{
							(Mirror > 0.f ? Right : Left).Add(V);
							(Mirror > 0.f ? RightRates : LeftRates).Add(W);
						}
					});
				}
				double MaxDifference = 0.0;
				for (int32 Index = 0; Index < Right.Num(); ++Index)
				{
					const FVector Mirrored(Left[Index].X, -Left[Index].Y, Left[Index].Z);
					const FVector MirroredRates(-LeftRates[Index].X, LeftRates[Index].Y, -LeftRates[Index].Z);
					MaxDifference = FMath::Max(MaxDifference, FMath::Max((Right[Index] - Mirrored).Size(), (RightRates[Index] - MirroredRates).Size()));
				}
				AddInfo(HzLabel(Dt) + FString::Printf(TEXT("mirror: %d samples, largest difference %.6f"), Right.Num(), MaxDifference));
				TestTrue(*(HzLabel(Dt) + FString::Printf(TEXT("mirrored input, mirrored path, largest difference %.6f"), MaxDifference)), Right.Num() > 10 && MaxDifference < 1e-3);
			}
		});
	});
}

#endif
