#include "Misc/AutomationTest.h"
#include "FlightControlParams.h"
#include "FlightDriftMode.h"
#include "FlightDriftState.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDriftModeSpec, "FlightControl.Core.FlightDriftMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr double SlideTolerance = 1e-4;

	static FFlightDriftState MakeState(int32 Direction, float Slide, float SlideRate = 0.f)
	{
		FFlightDriftState State;
		State.Direction = Direction;
		State.Slide = Slide;
		State.SlideRate = SlideRate;
		return State;
	}

	static bool IsSettled(const FFlightDriftState& State)
	{
		return State.Slide == static_cast<float>(State.Direction) && State.SlideRate == 0.f;
	}

	/** Steps until the slide sits on its direction; returns the seconds it took, or -1 when MaxSeconds ran out. */
	static double SecondsToSettle(FFlightDriftState& State, const FFlightControlParams& Control, float Hz, float MaxSeconds)
	{
		const float Dt = 1.f / Hz;
		for (int32 Step = 1; Step <= FMath::RoundToInt(MaxSeconds * Hz); ++Step)
		{
			FlightDriftMode::AdvanceSlide(State, Control, Dt);
			if (IsSettled(State))
			{
				return Step * static_cast<double>(Dt);
			}
		}
		return -1.0;
	}

END_DEFINE_SPEC(FFlightDriftModeSpec)

void FFlightDriftModeSpec::Define()
{
	Describe("DirectionAfter", [this]()
	{
		It("enters at |Turn| of 0.1 with the sign of the turn, and not under it", [this]()
		{
			TestEqual(TEXT("0.1 right"), FlightDriftMode::DirectionAfter(0, 0.1f, 40.0, 16.f), 1);
			TestEqual(TEXT("-0.1 left"), FlightDriftMode::DirectionAfter(0, -0.1f, 40.0, 16.f), -1);
			TestEqual(TEXT("1 right"), FlightDriftMode::DirectionAfter(0, 1.f, 40.0, 16.f), 1);
			TestEqual(TEXT("0.099 stays out"), FlightDriftMode::DirectionAfter(0, 0.099f, 40.0, 16.f), 0);
			TestEqual(TEXT("-0.099 stays out"), FlightDriftMode::DirectionAfter(0, -0.099f, 40.0, 16.f), 0);
			TestEqual(TEXT("0 stays out"), FlightDriftMode::DirectionAfter(0, 0.f, 40.0, 16.f), 0);
		});

		It("does not enter at or under the minimum speed", [this]()
		{
			TestEqual(TEXT("under"), FlightDriftMode::DirectionAfter(0, 1.f, 10.0, 16.f), 0);
			TestEqual(TEXT("at"), FlightDriftMode::DirectionAfter(0, 1.f, 16.0, 16.f), 0);
			TestEqual(TEXT("over"), FlightDriftMode::DirectionAfter(0, 1.f, 16.01, 16.f), 1);
		});

		It("flips when the turn against the drift is past 0.5, and keeps it at 0.5", [this]()
		{
			TestEqual(TEXT("right, -0.5 keeps"), FlightDriftMode::DirectionAfter(1, -0.5f, 40.0, 16.f), 1);
			TestEqual(TEXT("right, -0.51 flips"), FlightDriftMode::DirectionAfter(1, -0.51f, 40.0, 16.f), -1);
			TestEqual(TEXT("left, 0.5 keeps"), FlightDriftMode::DirectionAfter(-1, 0.5f, 40.0, 16.f), -1);
			TestEqual(TEXT("left, 0.51 flips"), FlightDriftMode::DirectionAfter(-1, 0.51f, 40.0, 16.f), 1);
			TestEqual(TEXT("right, centred keeps"), FlightDriftMode::DirectionAfter(1, 0.f, 40.0, 16.f), 1);
			TestEqual(TEXT("right, toward keeps"), FlightDriftMode::DirectionAfter(1, 1.f, 40.0, 16.f), 1);
		});

		It("keeps a running direction at any speed, standstill included", [this]()
		{
			TestEqual(TEXT("right at 0"), FlightDriftMode::DirectionAfter(1, 0.f, 0.0, 16.f), 1);
			TestEqual(TEXT("left under the minimum"), FlightDriftMode::DirectionAfter(-1, -1.f, 3.0, 16.f), -1);
			TestEqual(TEXT("flip at 0"), FlightDriftMode::DirectionAfter(1, -1.f, 0.0, 16.f), -1);
		});
	});

	Describe("AdvanceSlide", [this]()
	{
		It("reaches the drift side in under 0.6 s from 0 at 60 and 120 Hz", [this]()
		{
			const FFlightControlParams Control;
			for (const float Hz : { 60.f, 120.f })
			{
				for (const int32 Direction : { 1, -1 })
				{
					FFlightDriftState State = MakeState(Direction, 0.f);
					const double Seconds = SecondsToSettle(State, Control, Hz, 2.f);
					const FString What = FString::Printf(TEXT("%.0f Hz, direction %d"), Hz, Direction);
					TestTrue(*(What + TEXT(" settles")), Seconds > 0.0);
					TestTrue(*(What + TEXT(" in under 0.6 s")), Seconds < 0.6);
				}
			}
		});

		It("swings from +1 to -1 in 0.6 to 0.8 s at a switch time of 0.7 s, monotonic and without overshoot", [this]()
		{
			const FFlightControlParams Control;
			for (const float Hz : { 60.f, 120.f })
			{
				FFlightDriftState State = MakeState(-1, 1.f);
				const float Dt = 1.f / Hz;
				double Previous = State.Slide;
				double Lowest = State.Slide;
				bool bMonotonic = true;
				int32 Steps = 0;
				while (!IsSettled(State) && Steps < FMath::RoundToInt(3.f * Hz))
				{
					FlightDriftMode::AdvanceSlide(State, Control, Dt);
					++Steps;
					bMonotonic &= State.Slide <= Previous + 1e-6;
					Previous = State.Slide;
					Lowest = FMath::Min<double>(Lowest, State.Slide);
				}
				const FString What = FString::Printf(TEXT("%.0f Hz"), Hz);
				const double Seconds = Steps * static_cast<double>(Dt);
				TestTrue(*(What + TEXT(" settles on -1")), IsSettled(State));
				TestTrue(*(What + TEXT(" takes 0.6 s or more")), Seconds >= 0.6);
				TestTrue(*(What + TEXT(" takes 0.8 s or less")), Seconds <= 0.8);
				TestTrue(*(What + TEXT(" is monotonic")), bMonotonic);
				TestTrue(*(What + TEXT(" does not overshoot")), Lowest >= -1.0 - SlideTolerance);
			}
		});

		It("ends exactly on the new side when the direction reverses in the middle of a switch", [this]()
		{
			const FFlightControlParams Control;
			constexpr float Dt = 1.f / 60.f;
			FFlightDriftState State = MakeState(-1, 1.f);
			double Lowest = State.Slide;
			double Highest = State.Slide;
			const auto Step = [&]()
			{
				FlightDriftMode::AdvanceSlide(State, Control, Dt);
				Lowest = FMath::Min<double>(Lowest, State.Slide);
				Highest = FMath::Max<double>(Highest, State.Slide);
			};
			for (int32 I = 0; I < 18; ++I)
			{
				Step();
			}
			TestTrue(TEXT("in the middle of the switch"), State.Slide < 0.9f && State.Slide > -0.9f);
			State.Direction = 1;
			for (int32 I = 0; I < 180 && !IsSettled(State); ++I)
			{
				Step();
			}
			TestTrue(TEXT("settles on +1"), IsSettled(State));
			TestTrue(TEXT("never below -1"), Lowest >= -1.0 - SlideTolerance);
			TestTrue(TEXT("never above +1"), Highest <= 1.0 + SlideTolerance);
		});

		It("keeps the slide's acceleration under the angular acceleration bound while it moves, at the shortest switch time", [this]()
		{
			FFlightControlParams Control;
			Control.DriftSwitchSeconds = 0.1f;
			const double Bound = 0.85 * Control.MaxAngularAccel / Control.DriftAngleDeg;
			for (const float Hz : { 60.f, 120.f })
			{
				const float Dt = 1.f / Hz;
				FFlightDriftState State = MakeState(1, 0.f);
				double WorstAcceleration = 0.0;
				for (int32 Step = 0; Step < FMath::RoundToInt(2.f * Hz); ++Step)
				{
					if (Step == FMath::RoundToInt(0.15f * Hz))
					{
						State.Direction = -1;
					}
					const double RateBefore = State.SlideRate;
					FlightDriftMode::AdvanceSlide(State, Control, Dt);
					const bool bLanded = State.SlideRate == 0.f;
					if (!bLanded)
					{
						WorstAcceleration = FMath::Max(WorstAcceleration, FMath::Abs(State.SlideRate - RateBefore) / Dt);
					}
				}
				TestTrue(*FString::Printf(TEXT("%.0f Hz: worst %.3f under bound %.3f"), Hz, WorstAcceleration, Bound), WorstAcceleration <= Bound * (1.0 + 1e-3));
				TestTrue(*FString::Printf(TEXT("%.0f Hz: it did move"), Hz), WorstAcceleration > 0.9 * Bound);
			}
		});

		It("changes nothing for a Dt of 0, a negative Dt, NaN or infinity", [this]()
		{
			const FFlightControlParams Control;
			for (const float Dt : { 0.f, -0.016f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() })
			{
				FFlightDriftState State = MakeState(-1, 0.3f, 2.f);
				FlightDriftMode::AdvanceSlide(State, Control, Dt);
				const FString What = FString::Printf(TEXT("Dt %f"), Dt);
				TestEqual(*(What + TEXT(" Slide")), State.Slide, 0.3f);
				TestEqual(*(What + TEXT(" SlideRate")), State.SlideRate, 2.f);
			}
		});

		It("zeroes the slide and its rate at once with no direction", [this]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(0, 0.6f, 3.f);
			FlightDriftMode::AdvanceSlide(State, Control, 1.f / 60.f);
			TestEqual(TEXT("Slide"), State.Slide, 0.f);
			TestEqual(TEXT("SlideRate"), State.SlideRate, 0.f);
		});

		It("does not move when MaxAngularAccel is 0 or negative", [this]()
		{
			for (const float MaxAngularAccel : { 0.f, -100.f })
			{
				FFlightControlParams Control;
				Control.MaxAngularAccel = MaxAngularAccel;
				FFlightDriftState State = MakeState(1, 0.f);
				for (int32 Step = 0; Step < 120; ++Step)
				{
					FlightDriftMode::AdvanceSlide(State, Control, 1.f / 60.f);
				}
				const FString What = FString::Printf(TEXT("MaxAngularAccel %.0f"), MaxAngularAccel);
				TestEqual(*(What + TEXT(" Slide")), State.Slide, 0.f);
				TestEqual(*(What + TEXT(" SlideRate")), State.SlideRate, 0.f);
			}
		});

		It("clamps DriftSwitchSeconds and DriftAngleDeg to their limits", [this]()
		{
			FFlightControlParams Control;
			Control.DriftSwitchSeconds = 0.f;
			Control.DriftAngleDeg = 0.f;
			FFlightDriftState State = MakeState(1, 0.f);
			FlightDriftMode::AdvanceSlide(State, Control, 1.f / 60.f);
			TestTrue(TEXT("the first step is finite"), FMath::IsFinite(State.Slide) && FMath::IsFinite(State.SlideRate));
			const double Bound = 0.85 * Control.MaxAngularAccel / FlightCoreLimits::MinDriftAngle;
			TestTrue(TEXT("the rate gain is under the bound"), State.SlideRate <= Bound / 60.0 * (1.0 + 1e-3));
		});
	});

	Describe("ArcRateDeg", [this]()
	{
		It("is the neutral rate with the stick centred", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("right"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 0.f, Control), 35.0, 1e-6);
			TestEqual(TEXT("left"), FlightDriftMode::ArcRateDeg(MakeState(-1, -1.f), 0.f, Control), -35.0, 1e-6);
		});

		It("is the tight rate with the stick toward the drift, blended from neutral", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("right, full"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 1.f, Control), 60.0, 1e-6);
			TestEqual(TEXT("right, half"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 0.5f, Control), 47.5, 1e-6);
			TestEqual(TEXT("left, full"), FlightDriftMode::ArcRateDeg(MakeState(-1, -1.f), -1.f, Control), -60.0, 1e-6);
			TestEqual(TEXT("over full is clamped"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 3.f, Control), 60.0, 1e-6);
		});

		It("is the wide rate with the stick half way against the drift, blended from neutral", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("right, half against"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), -0.5f, Control), 15.0, 1e-6);
			TestEqual(TEXT("right, quarter against"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), -0.25f, Control), 25.0, 1e-6);
			TestEqual(TEXT("right, full against stays wide"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), -1.f, Control), 15.0, 1e-6);
			TestEqual(TEXT("left, half against"), FlightDriftMode::ArcRateDeg(MakeState(-1, -1.f), 0.5f, Control), -15.0, 1e-6);
		});

		It("scales with the slide and is 0 at slide 0", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("slide 0.5"), FlightDriftMode::ArcRateDeg(MakeState(1, 0.5f), 0.f, Control), 17.5, 1e-6);
			TestEqual(TEXT("slide 0"), FlightDriftMode::ArcRateDeg(MakeState(1, 0.f), 1.f, Control), 0.0, 1e-6);
			TestEqual(TEXT("slide through a switch, toward -1"), FlightDriftMode::ArcRateDeg(MakeState(-1, 0.5f), 0.f, Control), 17.5, 1e-6);
		});

		It("is 0 with no direction", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("no direction"), FlightDriftMode::ArcRateDeg(MakeState(0, 1.f), 1.f, Control), 0.0, 1e-6);
		});

		It("reads a negative tuning rate as 0", [this]()
		{
			FFlightControlParams Control;
			Control.DriftArcRateNeutral = -5.f;
			Control.DriftArcRateTight = -5.f;
			Control.DriftArcRateWide = -5.f;
			TestEqual(TEXT("neutral"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 0.f, Control), 0.0, 1e-6);
			TestEqual(TEXT("tight"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), 1.f, Control), 0.0, 1e-6);
			TestEqual(TEXT("wide"), FlightDriftMode::ArcRateDeg(MakeState(1, 1.f), -0.5f, Control), 0.0, 1e-6);
		});
	});

	Describe("HealthyDriftSide", [this]()
	{
		It("is the drift's direction on either side", [this]()
		{
			TestEqual(TEXT("right"), FlightDriftMode::HealthyDriftSide(MakeState(1, 1.f)), 1);
			TestEqual(TEXT("left"), FlightDriftMode::HealthyDriftSide(MakeState(-1, -1.f)), -1);
		});

		It("is 0 outside the drift mode, under grip loss and while the slide is broken", [this]()
		{
			TestEqual(TEXT("no direction"), FlightDriftMode::HealthyDriftSide(MakeState(0, 0.f)), 0);
			for (const int32 DriftSideDirection : { 1, -1 })
			{
				FFlightDriftState DriftSideLoss = MakeState(DriftSideDirection, static_cast<float>(DriftSideDirection));
				DriftSideLoss.GripLossRemaining = 0.2f;
				TestEqual(*FString::Printf(TEXT("grip loss, direction %d"), DriftSideDirection),
					FlightDriftMode::HealthyDriftSide(DriftSideLoss), 0);
				FFlightDriftState DriftSideBroken = MakeState(DriftSideDirection, static_cast<float>(DriftSideDirection));
				DriftSideBroken.bSlideBroken = true;
				TestEqual(*FString::Printf(TEXT("slide broken, direction %d"), DriftSideDirection),
					FlightDriftMode::HealthyDriftSide(DriftSideBroken), 0);
			}
		});
	});

	Describe("TargetArcRateDeg", [this]()
	{
		It("is the settled arc rate, independent of the slide, signed by the direction", [this]()
		{
			const FFlightControlParams Control;
			for (const int32 DriftArcDirection : { 1, -1 })
			{
				for (const float DriftArcTurn : { -1.f, -0.5f, 0.f, 0.5f, 1.f })
				{
					const double DriftArcSettled = FlightDriftMode::ArcRateDeg(MakeState(DriftArcDirection, static_cast<float>(DriftArcDirection)), DriftArcTurn, Control);
					for (const float DriftArcSlideShare : { 0.f, 0.3f, 1.f })
					{
						const float DriftArcSlide = DriftArcSlideShare * DriftArcDirection;
						const double DriftArcTarget = FlightDriftMode::TargetArcRateDeg(MakeState(DriftArcDirection, DriftArcSlide), DriftArcTurn, Control);
						const FString DriftArcWhat = FString::Printf(TEXT("direction %d, turn %.2f, slide %.2f"), DriftArcDirection, DriftArcTurn, DriftArcSlide);
						TestEqual(*(DriftArcWhat + TEXT(" equals the settled slide's arc")), DriftArcTarget, DriftArcSettled, 1e-6);
						TestTrue(*(DriftArcWhat + TEXT(" carries the direction's sign")), DriftArcTarget * DriftArcDirection > 0.0);
					}
				}
			}
		});

		It("reads the neutral, tight and wide rates from the params", [this]()
		{
			const FFlightControlParams Control;
			const FFlightDriftState DriftArcState = MakeState(1, 0.4f);
			TestEqual(TEXT("neutral"), FlightDriftMode::TargetArcRateDeg(DriftArcState, 0.f, Control), static_cast<double>(Control.DriftArcRateNeutral), 1e-6);
			TestEqual(TEXT("tight"), FlightDriftMode::TargetArcRateDeg(DriftArcState, 1.f, Control), static_cast<double>(Control.DriftArcRateTight), 1e-6);
			TestEqual(TEXT("wide"), FlightDriftMode::TargetArcRateDeg(DriftArcState, -0.5f, Control), static_cast<double>(Control.DriftArcRateWide), 1e-6);
		});

		It("is 0 outside the drift mode, under grip loss and while the slide is broken", [this]()
		{
			const FFlightControlParams Control;
			TestEqual(TEXT("no direction"), FlightDriftMode::TargetArcRateDeg(MakeState(0, 0.f), 1.f, Control), 0.0, 1e-6);
			FFlightDriftState DriftArcLoss = MakeState(1, 1.f);
			DriftArcLoss.GripLossRemaining = 0.2f;
			TestEqual(TEXT("grip loss"), FlightDriftMode::TargetArcRateDeg(DriftArcLoss, 1.f, Control), 0.0, 1e-6);
			TestEqual(TEXT("grip loss keeps ArcRateDeg's slide-scaled rate"), FlightDriftMode::ArcRateDeg(DriftArcLoss, 1.f, Control), static_cast<double>(Control.DriftArcRateTight), 1e-6);
			FFlightDriftState DriftArcBroken = MakeState(-1, -1.f);
			DriftArcBroken.bSlideBroken = true;
			TestEqual(TEXT("slide broken"), FlightDriftMode::TargetArcRateDeg(DriftArcBroken, -1.f, Control), 0.0, 1e-6);
			TestEqual(TEXT("slide broken keeps ArcRateDeg's slide-scaled rate"), FlightDriftMode::ArcRateDeg(DriftArcBroken, -1.f, Control), -static_cast<double>(Control.DriftArcRateTight), 1e-6);
		});

		It("reads a negative tuning rate as 0", [this]()
		{
			FFlightControlParams Control;
			Control.DriftArcRateTight = -5.f;
			TestEqual(TEXT("tight"), FlightDriftMode::TargetArcRateDeg(MakeState(1, 1.f), 1.f, Control), 0.0, 1e-6);
		});
	});

	Describe("SignedSlipDeg", [this]()
	{
		It("is + with the nose right of the path and - with it left", [this]()
		{
			TestEqual(TEXT("aligned"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 0), FVector(1, 0, 0)), 0.0, 1e-6);
			TestEqual(TEXT("nose right"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 0), FVector(1, 1, 0)), 45.0, 1e-6);
			TestEqual(TEXT("nose left"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 0), FVector(1, -1, 0)), -45.0, 1e-6);
			TestEqual(TEXT("path left of the nose"), FlightDriftMode::SignedSlipDeg(FVector(0, -100, 0), FVector(1, 0, 0)), 90.0, 1e-6);
		});

		It("wraps at 180 degrees", [this]()
		{
			const FVector PathYaw170(FMath::Cos(FMath::DegreesToRadians(170.0)), FMath::Sin(FMath::DegreesToRadians(170.0)), 0.0);
			const FVector NoseYawMinus170(FMath::Cos(FMath::DegreesToRadians(-170.0)), FMath::Sin(FMath::DegreesToRadians(-170.0)), 0.0);
			TestEqual(TEXT("through 180, nose right"), FlightDriftMode::SignedSlipDeg(PathYaw170, NoseYawMinus170), 20.0, 1e-6);
			TestEqual(TEXT("through 180, nose left"), FlightDriftMode::SignedSlipDeg(NoseYawMinus170, PathYaw170), -20.0, 1e-6);
			TestEqual(TEXT("opposite"), FMath::Abs(FlightDriftMode::SignedSlipDeg(FVector(1, 0, 0), FVector(-1, 0, 0))), 180.0, 1e-6);
		});

		It("uses the horizontal heading only", [this]()
		{
			TestEqual(TEXT("climbing path"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 100), FVector(1, 1, 0)), 45.0, 1e-6);
			TestEqual(TEXT("pitched nose"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 0), FVector(1, 1, 50)), 45.0, 1e-6);
		});

		It("is 0 when the velocity or the nose has no horizontal heading", [this]()
		{
			TestEqual(TEXT("vertical velocity"), FlightDriftMode::SignedSlipDeg(FVector(0, 0, 100), FVector(1, 1, 0)), 0.0, 1e-6);
			TestEqual(TEXT("zero velocity"), FlightDriftMode::SignedSlipDeg(FVector::ZeroVector, FVector(1, 1, 0)), 0.0, 1e-6);
			TestEqual(TEXT("vertical nose"), FlightDriftMode::SignedSlipDeg(FVector(100, 0, 0), FVector(0, 0, 1)), 0.0, 1e-6);
		});
	});

	Describe("SlideAccel", [this]()
	{
		It("is the rate's change over the step, within the acceleration bound, also on the landing step", [this]()
		{
			const FFlightControlParams Control;
			const double Bound = FMath::Min(8.0 / (0.7 * 0.7), 0.85 * Control.MaxAngularAccel / Control.DriftAngleDeg);
			for (const float Hz : { 60.f, 120.f })
			{
				const float Dt = 1.f / Hz;
				FFlightDriftState State = MakeState(1, 0.f);
				float PreviousRate = 0.f;
				double MaxAccel = 0.0;
				bool bSawLanding = false;
				for (int32 Step = 0; Step < FMath::RoundToInt(2.f * Hz); ++Step)
				{
					FlightDriftMode::AdvanceSlide(State, Control, Dt);
					MaxAccel = FMath::Max(MaxAccel, static_cast<double>(FMath::Abs(State.SlideAccel)));
					if (IsSettled(State) && PreviousRate != 0.f)
					{
						bSawLanding = true;
						TestTrue(*FString::Printf(TEXT("%.0f Hz: the landing step brakes, accel %.3f"), Hz, State.SlideAccel), State.SlideAccel < 0.f && State.SlideAccel >= -Bound - 1e-3);
					}
					else if (!IsSettled(State))
					{
						TestEqual(*FString::Printf(TEXT("%.0f Hz: accel is the rate's change"), Hz), State.SlideAccel, FMath::Clamp((State.SlideRate - PreviousRate) / Dt, -static_cast<float>(Bound), static_cast<float>(Bound)), 1e-2f);
					}
					PreviousRate = State.SlideRate;
				}
				TestTrue(*FString::Printf(TEXT("%.0f Hz: accel %.3f within the bound %.3f"), Hz, MaxAccel, Bound), MaxAccel <= Bound + 1e-3);
				TestTrue(*FString::Printf(TEXT("%.0f Hz: the slide landed"), Hz), bSawLanding);
				TestEqual(*FString::Printf(TEXT("%.0f Hz: at rest on the goal"), Hz), State.SlideAccel, 0.f);
			}
		});

		It("is 0 outside the mode", [this]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(0, 0.5f, 2.f);
			State.SlideAccel = 3.f;
			FlightDriftMode::AdvanceSlide(State, Control, 1.f / 60.f);
			TestEqual(TEXT("accel"), State.SlideAccel, 0.f);
		});
	});

	Describe("NextPathDirection", [this]()
	{
		const auto Heading = [](const FVector& Direction) { return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)); };
		const auto Elevation = [](const FVector& Direction) { return FMath::RadiansToDegrees(FMath::Asin(Direction.Z)); };

		It("turns the heading by the arc rate and leaves the elevation closing on the nose's", [this, Heading, Elevation]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(1, 1.f);
			const float Dt = 1.f / 60.f;
			const FVector Path(FMath::Cos(FMath::DegreesToRadians(-35.0)), FMath::Sin(FMath::DegreesToRadians(-35.0)), 0.0);
			const FVector Next = FlightDriftMode::NextPathDirection(State, Path * 30.0, FVector::ForwardVector, 0.f, Control, Dt);
			TestEqual(TEXT("heading turned by the neutral arc"), Heading(Next), -35.0 + 35.0 * Dt, 1e-4);
			TestEqual(TEXT("level stays level"), Elevation(Next), 0.0, 1e-6);
			TestEqual(TEXT("a unit direction"), Next.Size(), 1.0, 1e-9);

			const FVector Climbing = FVector(FMath::Cos(FMath::DegreesToRadians(40.0)), 0.0, FMath::Sin(FMath::DegreesToRadians(40.0)));
			const FVector Up = FlightDriftMode::NextPathDirection(State, Path * 30.0, Climbing, 0.f, Control, Dt);
			TestEqual(TEXT("elevation closes by 1 - e^(-AlignGain Dt)"), Elevation(Up), 40.0 * (1.0 - FMath::Exp(-8.0 * Dt)), 1e-4);
		});

		It("keeps the velocity's direction and sets bSlideBroken while the grip is lost", [this, Heading]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(1, 1.f);
			State.GripLossRemaining = 0.3f;
			const FVector Reversed(-20.0, 5.0, 0.0);
			const FVector Next = FlightDriftMode::NextPathDirection(State, Reversed, FVector::ForwardVector, 1.f, Control, 1.f / 60.f);
			TestTrue(TEXT("same direction"), Next.Equals(Reversed.GetSafeNormal(), 1e-9));
			TestTrue(TEXT("broken"), State.bSlideBroken);
		});

		It("closes the slip error after the grip loss and clears bSlideBroken within 5 deg", [this]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(1, 1.f);
			State.bSlideBroken = true;
			const float Dt = 1.f / 60.f;
			// The path points straight back from the nose: the error is 35 - 180 = -145, wrapped to -145.
			FVector Path = FVector(-1.0, 0.0, 0.0);
			int32 Steps = 0;
			while (State.bSlideBroken && Steps < 600)
			{
				Path = FlightDriftMode::NextPathDirection(State, Path * 20.0, FVector::ForwardVector, 0.f, Control, Dt);
				++Steps;
			}
			TestFalse(TEXT("formed again"), State.bSlideBroken);
			TestTrue(*FString::Printf(TEXT("in %d steps, under 1.5 s"), Steps), Steps < 90);
			TestTrue(*FString::Printf(TEXT("slip %.2f near the slide angle"), FlightDriftMode::SignedSlipDeg(Path, FVector::ForwardVector)), FMath::Abs(FlightDriftMode::SignedSlipDeg(Path, FVector::ForwardVector) - 35.0) < 6.0);
		});

		It("takes the nose's heading less the slide angle and the nose's elevation at rest", [this, Heading, Elevation]()
		{
			const FFlightControlParams Control;
			FFlightDriftState State = MakeState(1, 1.f);
			State.bSlideBroken = true;
			const FVector Nose(FMath::Cos(FMath::DegreesToRadians(30.0)) * FMath::Cos(FMath::DegreesToRadians(20.0)),
				FMath::Sin(FMath::DegreesToRadians(30.0)) * FMath::Cos(FMath::DegreesToRadians(20.0)), FMath::Sin(FMath::DegreesToRadians(20.0)));
			const FVector Next = FlightDriftMode::NextPathDirection(State, FVector::ZeroVector, Nose, 0.f, Control, 1.f / 60.f);
			TestEqual(TEXT("heading"), Heading(Next), 30.0 - 35.0, 1e-6);
			TestEqual(TEXT("elevation"), Elevation(Next), 20.0, 1e-6);
			TestFalse(TEXT("nothing is left to break"), State.bSlideBroken);
		});
	});
}

#endif
