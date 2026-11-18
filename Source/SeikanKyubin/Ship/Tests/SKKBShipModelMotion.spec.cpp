#include "Misc/AutomationTest.h"

#include "Ship/SKKBShipModelMotion.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipModelMotionSpec, "SKKB.Ship.ModelMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/**
	 * The wing numbers the expectations below are worked out from, written out here so they do not move with the game's:
	 * an 8 deg limit at 0.1 deg per m/s^2, a 2 Hz spring at 0.4 of critical damping.
	 */
	static FSKKBWingSwingParams TestWingParams()
	{
		FSKKBWingSwingParams Numbers;
		Numbers.MaxDeg = 8.f;
		Numbers.GainDegPerMs2 = 0.1f;
		Numbers.FrequencyHz = 2.f;
		Numbers.DampingRatio = 0.4f;
		return Numbers;
	}

	static bool IsFinite(const FVector& Value)
	{
		return FMath::IsFinite(Value.X) && FMath::IsFinite(Value.Y) && FMath::IsFinite(Value.Z);
	}

END_DEFINE_SPEC(FSKKBShipModelMotionSpec)

void FSKKBShipModelMotionSpec::Define()
{
	Describe("FSKKBWingSwing", [this]()
	{
		It("returns to centre with no acceleration", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			Wing.AngleDeg = 6.f;
			Wing.RateDegS = 0.f;
			for (int32 StepIndex = 0; StepIndex < 180; ++StepIndex)
			{
				Wing.Step(0.f, 1.f / 60.f, Params);
			}
			TestTrue(*FString::Printf(TEXT("3 s later the angle is %.5f"), Wing.AngleDeg), FMath::Abs(Wing.AngleDeg) < 0.01f);
		});

		It("settles on the target under a constant acceleration", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			for (int32 StepIndex = 0; StepIndex < 180; ++StepIndex)
			{
				Wing.Step(50.f, 1.f / 60.f, Params);
			}
			TestEqual(TEXT("TargetDeg(50)"), FSKKBWingSwing::TargetDeg(50.f, Params), -5.f, 1e-5f);
			TestEqual(*FString::Printf(TEXT("3 s later the angle is %.5f"), Wing.AngleDeg), Wing.AngleDeg, -5.f, 0.01f);
		});

		It("never passes the limit", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			for (int32 StepIndex = 0; StepIndex < 60; ++StepIndex)
			{
				Wing.Step(10000.f, 1.f / 60.f, Params);
				TestTrue(*FString::Printf(TEXT("step %d: the angle is %.5f"), StepIndex, Wing.AngleDeg),
					FMath::Abs(Wing.AngleDeg) <= Params.MaxDeg + 1e-4f);
			}
			TestEqual(TEXT("TargetDeg(10000)"), FSKKBWingSwing::TargetDeg(10000.f, Params), -8.f, 1e-5f);
			TestEqual(TEXT("TargetDeg(-10000)"), FSKKBWingSwing::TargetDeg(-10000.f, Params), 8.f, 1e-5f);
		});

		It("recovers from one impact frame", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			Wing.Step(10000.f, 1.f / 60.f, Params);
			TestTrue(*FString::Printf(TEXT("the impact frame leaves angle %.5f rate %.5f"), Wing.AngleDeg, Wing.RateDegS),
				FMath::IsFinite(Wing.AngleDeg) && FMath::IsFinite(Wing.RateDegS) && FMath::Abs(Wing.AngleDeg) <= Params.MaxDeg + 1e-4f);
			for (int32 StepIndex = 0; StepIndex < 180; ++StepIndex)
			{
				Wing.Step(0.f, 1.f / 60.f, Params);
				TestTrue(*FString::Printf(TEXT("step %d: angle %.5f rate %.5f"), StepIndex, Wing.AngleDeg, Wing.RateDegS),
					FMath::IsFinite(Wing.AngleDeg) && FMath::IsFinite(Wing.RateDegS)
						&& FMath::Abs(Wing.AngleDeg) <= Params.MaxDeg + 1e-4f);
			}
			TestTrue(*FString::Printf(TEXT("3 s later the angle is %.5f"), Wing.AngleDeg), FMath::Abs(Wing.AngleDeg) < 0.01f);
		});

		It("releases from the clamp", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			for (int32 StepIndex = 0; StepIndex < 60; ++StepIndex)
			{
				Wing.Step(10000.f, 1.f / 60.f, Params);
			}
			TestEqual(*FString::Printf(TEXT("held at the limit: %.5f"), Wing.AngleDeg), Wing.AngleDeg, -8.f, 1e-4f);
			for (int32 StepIndex = 0; StepIndex < 5; ++StepIndex)
			{
				Wing.Step(0.f, 1.f / 60.f, Params);
			}
			TestTrue(*FString::Printf(TEXT("5 steps after release the angle is %.5f"), Wing.AngleDeg), Wing.AngleDeg > -8.f + 0.01f);
			for (int32 StepIndex = 0; StepIndex < 180; ++StepIndex)
			{
				Wing.Step(0.f, 1.f / 60.f, Params);
			}
			TestTrue(*FString::Printf(TEXT("3 s after release the angle is %.5f"), Wing.AngleDeg), FMath::Abs(Wing.AngleDeg) < 0.01f);
		});

		It("does not blow up on a hitch", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			Wing.AngleDeg = 6.f;
			Wing.RateDegS = 0.f;
			Wing.Step(0.f, 0.5f, Params);
			TestTrue(*FString::Printf(TEXT("a 0.5 s step leaves angle %.5f rate %.5f"), Wing.AngleDeg, Wing.RateDegS),
				FMath::IsFinite(Wing.AngleDeg) && FMath::IsFinite(Wing.RateDegS) && FMath::Abs(Wing.AngleDeg) <= Params.MaxDeg + 1e-4f);
			// The 0.25 s cap and the 1/120 s substeps, not just the clamp: one step at the right rate of -1.4484.
			TestEqual(*FString::Printf(TEXT("one hitch leaves the angle at %.5f"), Wing.AngleDeg), Wing.AngleDeg, -1.4484f, 0.02f);

			// Five more hitches recentre the wing instead of tipping it from one limit to the other.
			for (int32 Hitch = 0; Hitch < 5; ++Hitch)
			{
				Wing.Step(0.f, 0.5f, Params);
			}
			TestTrue(*FString::Printf(TEXT("five hitches later the angle is %.5f"), Wing.AngleDeg), FMath::Abs(Wing.AngleDeg) < 0.01f);

			const float HeldAngleDeg = Wing.AngleDeg;
			const float HeldRateDegS = Wing.RateDegS;
			Wing.Step(0.f, 0.f, Params);
			TestEqual(TEXT("a zero step keeps the angle"), Wing.AngleDeg, HeldAngleDeg, 0.f);
			TestEqual(TEXT("a zero step keeps the rate"), Wing.RateDegS, HeldRateDegS, 0.f);
			Wing.Step(0.f, -1.f, Params);
			TestEqual(TEXT("a negative step keeps the angle"), Wing.AngleDeg, HeldAngleDeg, 0.f);
			TestEqual(TEXT("a negative step keeps the rate"), Wing.RateDegS, HeldRateDegS, 0.f);
		});

		It("swings past the centre once when underdamped", [this]()
		{
			const FSKKBWingSwingParams Params = TestWingParams();
			FSKKBWingSwing Wing;
			Wing.AngleDeg = 6.f;
			Wing.RateDegS = 0.f;
			float MinimumAngleDeg = Wing.AngleDeg;
			for (int32 StepIndex = 0; StepIndex < 120; ++StepIndex)
			{
				Wing.Step(0.f, 1.f / 60.f, Params);
				MinimumAngleDeg = FMath::Min(MinimumAngleDeg, Wing.AngleDeg);
			}
			TestTrue(*FString::Printf(TEXT("the minimum angle over 2 s is %.5f"), MinimumAngleDeg), MinimumAngleDeg < -0.5f);
			TestTrue(*FString::Printf(TEXT("the minimum angle over 2 s is %.5f"), MinimumAngleDeg), MinimumAngleDeg > -6.f);
		});
	});

	Describe("FSKKBPointAccel", [this]()
	{
		It("measures a constant acceleration", [this]()
		{
			FSKKBPointAccel PointAccel;
			const float Dt = 1.f / 60.f;
			FVector Result = FVector::ZeroVector;
			for (int32 Sample = 0; Sample <= 30; ++Sample)
			{
				const double TimeS = Sample * static_cast<double>(Dt);
				const FVector PositionCm(0.0, 0.0, 0.5 * 300.0 * TimeS * TimeS);
				Result = PointAccel.Step(PositionCm, Dt);
			}
			TestTrue(*FString::Printf(TEXT("0.5 s gives %s"), *Result.ToString()), IsFinite(Result));
			TestEqual(*FString::Printf(TEXT("0.5 s gives %s"), *Result.ToString()), Result, FVector(0.0, 0.0, 3.0), 0.03f);
		});

		It("measures across uneven frames", [this]()
		{
			FSKKBPointAccel PointAccel;
			// The trajectory's first sample at t = 0; its step length is never used, but must be positive.
			PointAccel.Step(FVector::ZeroVector, 1.f / 120.f);
			double TimeS = 0.0;
			for (int32 Sample = 0; Sample < 50; ++Sample)
			{
				const float Dt = (Sample % 2 == 0) ? 1.f / 120.f : 1.f / 30.f;
				TimeS += static_cast<double>(Dt);
				const FVector PositionCm(0.0, 0.0, 0.5 * 300.0 * TimeS * TimeS);
				const FVector Result = PointAccel.Step(PositionCm, Dt);
				if (TimeS >= 0.5 - 1e-9)
				{
					TestTrue(*FString::Printf(TEXT("t = %.4f s gives %s"), TimeS, *Result.ToString()), IsFinite(Result));
					TestEqual(*FString::Printf(TEXT("t = %.4f s gives %s"), TimeS, *Result.ToString()), Result, FVector(0.0, 0.0, 3.0), 0.01f);
				}
			}
		});

		It("smooths a sudden acceleration", [this]()
		{
			FSKKBPointAccel PointAccel;
			const float Dt = 1.f / 60.f;
			const double H = static_cast<double>(Dt);
			for (int32 Rest = 0; Rest < 10; ++Rest)
			{
				PointAccel.Step(FVector::ZeroVector, Dt);
			}

			// A discrete velocity ramp: the velocity rises by 300 cm/s every 1/60 s from the first moved sample,
			// so its raw acceleration is exactly 3 m/s^2 from that sample on.
			FVector Results[8];
			for (int32 Moved = 1; Moved <= 8; ++Moved)
			{
				const double N = Moved;
				const double ZCm = 0.5 * 300.0 * H * H * N * (N + 1.0);
				Results[Moved - 1] = PointAccel.Step(FVector(0.0, 0.0, ZCm), Dt);
			}

			TestTrue(*FString::Printf(TEXT("the first moved sample gives %s"), *Results[0].ToString()), Results[0].Z > 0.0);
			// The first raw value is 3 m/s^2; a 1/60 s step of a 0.05 s smoothing covers 1 - e^(-1/3) of it.
			TestEqual(*FString::Printf(TEXT("the first result is %s"), *Results[0].ToString()), Results[0],
				FVector(0.0, 0.0, 3.0 * 0.283469), 0.02f);
			for (int32 Moved = 1; Moved <= 8; ++Moved)
			{
				// e^(-n/3) is still above 0.05 for the first eight samples, so none reaches 95 percent of 3.
				TestTrue(*FString::Printf(TEXT("sample %d is %s"), Moved, *Results[Moved - 1].ToString()),
					Results[Moved - 1].Z < 3.0 * 0.95);
			}
		});

		It("eases into a physical onset", [this]()
		{
			FSKKBPointAccel PointAccel;
			const float Dt = 1.f / 60.f;
			const double H = static_cast<double>(Dt);
			for (int32 Rest = 0; Rest < 10; ++Rest)
			{
				PointAccel.Step(FVector::ZeroVector, Dt);
			}

			// p(t) = 150 t^2 cm sampled from t = 1/60 s: the first interval's mean velocity is a h / 2, so its
			// raw acceleration is half the true one.
			const FVector Result1 = PointAccel.Step(FVector(0.0, 0.0, 0.5 * 300.0 * H * H), Dt);
			const FVector Result2 = PointAccel.Step(FVector(0.0, 0.0, 0.5 * 300.0 * 4.0 * H * H), Dt);
			TestEqual(*FString::Printf(TEXT("the first result is %s"), *Result1.ToString()), Result1, FVector(0.0, 0.0, 0.4252), 0.02f);
			TestEqual(*FString::Printf(TEXT("the second result is %s"), *Result2.ToString()), Result2, FVector(0.0, 0.0, 1.1551), 0.02f);
		});

		It("reports nothing for two steps after a reset", [this]()
		{
			FSKKBPointAccel PointAccel;
			const float Dt = 1.f / 60.f;
			for (int32 Sample = 0; Sample <= 30; ++Sample)
			{
				const double TimeS = Sample * static_cast<double>(Dt);
				PointAccel.Step(FVector(0.0, 0.0, 0.5 * 3000.0 * TimeS * TimeS), Dt);
			}

			PointAccel.Reset();

			// 1e6 cm away and moving at a constant 20 m/s: no acceleration, but plenty of history to leak.
			const FVector StartCm(1.0e6, 0.0, 0.0);
			const FVector VelocityCmS(0.0, 2000.0, 0.0);
			for (int32 Sample = 0; Sample < 20; ++Sample)
			{
				const FVector PositionCm = StartCm + VelocityCmS * (Sample * static_cast<double>(Dt));
				const FVector Result = PointAccel.Step(PositionCm, Dt);
				if (Sample < 2)
				{
					TestTrue(*FString::Printf(TEXT("step %d after the reset is exactly zero: %s"), Sample, *Result.ToString()),
						Result == FVector::ZeroVector);
				}
				else
				{
					TestTrue(*FString::Printf(TEXT("step %d after the reset is %s"), Sample, *Result.ToString()),
						IsFinite(Result) && Result.Size() < 0.1);
				}
			}
		});

		It("ignores a zero time step", [this]()
		{
			FSKKBPointAccel Plain;
			FSKKBPointAccel Paused;
			const float Dt = 1.f / 60.f;
			for (int32 Sample = 0; Sample <= 30; ++Sample)
			{
				const double TimeS = Sample * static_cast<double>(Dt);
				const FVector PositionCm(0.0, 0.0, 0.5 * 300.0 * TimeS * TimeS);
				const FVector PlainResult = Plain.Step(PositionCm, Dt);
				const FVector PausedResult = Paused.Step(PositionCm, Dt);
				TestEqual(*FString::Printf(TEXT("sample %d matches the run without it"), Sample), PausedResult, PlainResult, 1e-6f);
				if (Sample == 10)
				{
					const FVector ZeroResult = Paused.Step(FVector(123456.0, -78910.0, 0.0), 0.f);
					TestEqual(*FString::Printf(TEXT("a zero step returns the last result %s, not %s"),
						*PausedResult.ToString(), *ZeroResult.ToString()), ZeroResult, PausedResult, 0.f);
				}
			}
		});
	});

	Describe("SKKBDishMotion", [this]()
	{
		It("turns at its speed", [this]()
		{
			TestEqual(TEXT("2 s at 45 deg/s"), SKKBDishMotion::YawDeg(2.0, 45.f), 90.f, 1e-4f);
			TestEqual(TEXT("10 s at 45 deg/s wraps"), SKKBDishMotion::YawDeg(10.0, 45.f), 90.f, 1e-4f);
			TestEqual(TEXT("1 s at -45 deg/s wraps below zero"), SKKBDishMotion::YawDeg(1.0, -45.f), 315.f, 1e-4f);
			TestEqual(TEXT("a full turn is 0, not 360"), SKKBDishMotion::YawDeg(8.0, 45.f), 0.f, 1e-4f);
		});

		It("tilts between its limits", [this]()
		{
			TestEqual(TEXT("t = 0"), SKKBDishMotion::PitchDeg(0.0, 0.f, 40.f, 4.f), 0.f, 1e-4f);
			TestEqual(TEXT("t = 1 s"), SKKBDishMotion::PitchDeg(1.0, 0.f, 40.f, 4.f), 20.f, 1e-4f);
			TestEqual(TEXT("t = 2 s"), SKKBDishMotion::PitchDeg(2.0, 0.f, 40.f, 4.f), 40.f, 1e-4f);
			TestEqual(TEXT("t = 4 s"), SKKBDishMotion::PitchDeg(4.0, 0.f, 40.f, 4.f), 0.f, 1e-4f);

			for (int32 Sample = 0; Sample < 400; ++Sample)
			{
				const double TimeS = Sample * (8.0 / 400.0);
				const float PitchDeg = SKKBDishMotion::PitchDeg(TimeS, 0.f, 40.f, 4.f);
				TestTrue(*FString::Printf(TEXT("t = %.3f s: %.4f"), TimeS, PitchDeg), PitchDeg >= -1e-4f && PitchDeg <= 40.f + 1e-4f);
				TestEqual(*FString::Printf(TEXT("swapped limits at t = %.3f s"), TimeS),
					SKKBDishMotion::PitchDeg(TimeS, 40.f, 0.f, 4.f), PitchDeg, 1e-6f);
			}

			TestEqual(TEXT("no period returns MinDeg"), SKKBDishMotion::PitchDeg(3.0, 10.f, 30.f, 0.f), 10.f, 1e-4f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
