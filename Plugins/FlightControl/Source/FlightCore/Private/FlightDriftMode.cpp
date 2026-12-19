#include "FlightDriftMode.h"

#include "FlightControlParams.h"
#include "FlightCoreLimits.h"
#include "FlightDriftState.h"

namespace
{
	// Accelerating then braking over a travel of 2 takes SwitchSeconds when a = 8 / SwitchSeconds^2.
	constexpr double SwitchAccelerationNumerator = 8.0;

	/** Share of MaxAngularAccel the slide may use, leaving the rest for the rate controller's feedback. */
	constexpr double AngularAccelShare = 0.85;

	/** Squared-length floor of a horizontal vector under which it has no heading. */
	constexpr double MinHeadingLengthSquared = 1e-6;

	/** Gain of the nose's yaw rate on the wanted rate, 1/s: the nose's yaw acceleration per deg/s of rate error. */
	constexpr double NoseYawRateGain = 10.0;

	/** Gain of the wanted yaw rate on the slip error, deg/s per deg. */
	constexpr double NoseSlipGain = 6.0;

	/** A broken slide counts as formed again once the slip is this close to the commanded slide, deg. */
	constexpr double SlideFormedErrorDeg = 5.0;

	double SlideAngleDeg(const FFlightControlParams& Control)
	{
		return FMath::Clamp(Control.DriftAngleDeg, FlightCoreLimits::MinDriftAngle, FlightCoreLimits::MaxDriftAngle);
	}

	/** The stick's path rate, deg/s, without the slide: neutral, tight toward the drift, wide half way against it. */
	double DriftPathRateDeg(int32 Direction, float Turn, const FFlightControlParams& Control)
	{
		const double Neutral = FMath::Max(Control.DriftArcRateNeutral, 0.f);
		const double Tight = FMath::Max(Control.DriftArcRateTight, 0.f);
		const double Wide = FMath::Max(Control.DriftArcRateWide, 0.f);
		const double TowardDrift = FMath::Clamp(Turn * Direction, -1.f, 1.f);
		return TowardDrift >= 0.0
			? FMath::Lerp(Neutral, Tight, TowardDrift)
			: FMath::Lerp(Neutral, Wide, FMath::Min(1.0, -TowardDrift / FlightDriftMode::FlipTurnThreshold));
	}

	/** The slide's acceleration, 1/s^2; 0 holds the slide still. */
	double SlideAcceleration(const FFlightControlParams& Control)
	{
		const double SwitchSeconds = FMath::Max(Control.DriftSwitchSeconds, FlightCoreLimits::MinDriftSwitchSeconds);
		const double SwitchLimit = SwitchAccelerationNumerator / (SwitchSeconds * SwitchSeconds);
		const double NoseLimit = AngularAccelShare * FMath::Max(Control.MaxAngularAccel, 0.f) / SlideAngleDeg(Control);
		return FMath::Min(SwitchLimit, NoseLimit);
	}

	/** The fastest rate that still stops on the goal in fixed steps; the continuous sqrt(2ad) brakes a step too late. */
	double BrakingRate(double Distance, double MaxRateChange, double Dt)
	{
		if (MaxRateChange <= 0.0)
		{
			return 0.0;
		}
		const double StepsToStop = 0.5 * (FMath::Sqrt(1.0 + 8.0 * Distance / (MaxRateChange * Dt)) - 1.0);
		return FMath::Min(StepsToStop * MaxRateChange, Distance / Dt);
	}

	double HeadingYawDeg(const FVector& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	}

	bool HasHeading(const FVector& Direction)
	{
		return FVector2D(Direction.X, Direction.Y).SizeSquared() > MinHeadingLengthSquared;
	}

	/** The angle above the ground plane, deg; 0 for a zero vector. */
	double ElevationDeg(const FVector& Direction)
	{
		const double Length = Direction.Size();
		return Length > 0.0 ? FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Direction.Z / Length, -1.0, 1.0))) : 0.0;
	}

	FVector UnitDirection(double YawDeg, double ElevationDegrees)
	{
		const double Yaw = FMath::DegreesToRadians(YawDeg);
		const double Elevation = FMath::DegreesToRadians(ElevationDegrees);
		return FVector(FMath::Cos(Elevation) * FMath::Cos(Yaw), FMath::Cos(Elevation) * FMath::Sin(Yaw), FMath::Sin(Elevation));
	}

	/** Stores the slide and its rate; the acceleration is the rate's change over the step, within the bound. */
	void StoreSlide(FFlightDriftState& State, double Slide, double Rate, double Acceleration, float Dt)
	{
		const double Change = (Rate - State.SlideRate) / Dt;
		State.SlideAccel = static_cast<float>(FMath::Clamp(Change, -Acceleration, Acceleration));
		State.Slide = static_cast<float>(Slide);
		State.SlideRate = static_cast<float>(Rate);
	}
}

namespace FlightDriftMode
{
	int32 DirectionAfter(int32 Direction, float Turn, double SpeedMs, float MinSpeedMs)
	{
		if (Direction == 0)
		{
			const bool bEnters = FMath::Abs(Turn) >= EnterTurnThreshold && SpeedMs > MinSpeedMs;
			return bEnters ? (Turn > 0.f ? 1 : -1) : 0;
		}
		const int32 Current = Direction > 0 ? 1 : -1;
		return Turn * Current < -FlipTurnThreshold ? -Current : Current;
	}

	double ArcRateDeg(const FFlightDriftState& State, float Turn, const FFlightControlParams& Control)
	{
		if (State.Direction == 0)
		{
			return 0.0;
		}
		return DriftPathRateDeg(State.Direction, Turn, Control) * State.Slide;
	}

	int32 HealthyDriftSide(const FFlightDriftState& State)
	{
		if (State.Direction == 0 || State.GripLossRemaining > 0.f || State.bSlideBroken)
		{
			return 0;
		}
		return State.Direction;
	}

	double TargetArcRateDeg(const FFlightDriftState& State, float Turn, const FFlightControlParams& Control)
	{
		const int32 DriftHealthySide = HealthyDriftSide(State);
		if (DriftHealthySide == 0)
		{
			return 0.0;
		}
		return DriftHealthySide * DriftPathRateDeg(DriftHealthySide, Turn, Control);
	}

	void AdvanceSlide(FFlightDriftState& State, const FFlightControlParams& Control, float Dt)
	{
		if (!FMath::IsFinite(Dt) || Dt <= 0.f)
		{
			return;
		}
		if (State.Direction == 0)
		{
			State.Slide = 0.f;
			State.SlideRate = 0.f;
			State.SlideAccel = 0.f;
			return;
		}

		const double Acceleration = SlideAcceleration(Control);
		const double Goal = State.Direction > 0 ? 1.0 : -1.0;
		const double Distance = Goal - State.Slide;
		const double Sign = Distance >= 0.0 ? 1.0 : -1.0;
		const double MaxRateChange = Acceleration * Dt;
		const double WantedRate = Sign * BrakingRate(FMath::Abs(Distance), MaxRateChange, Dt);
		const double Rate = State.SlideRate + FMath::Clamp(WantedRate - State.SlideRate, -MaxRateChange, MaxRateChange);
		const double Next = State.Slide + Rate * Dt;

		const bool bReachesGoal = (Goal - State.Slide) * (Goal - Next) <= 0.0;
		if (bReachesGoal && FMath::Abs(Rate) <= 2.0 * MaxRateChange)
		{
			StoreSlide(State, Goal, 0.0, Acceleration, Dt);
			return;
		}

		const bool bPastLimit = FMath::Abs(Next) > 1.0;
		StoreSlide(State, FMath::Clamp(Next, -1.0, 1.0), bPastLimit ? 0.0 : Rate, Acceleration, Dt);
	}

	double SignedSlipDeg(const FVector& Velocity, const FVector& Nose)
	{
		if (!HasHeading(Velocity) || !HasHeading(Nose))
		{
			return 0.0;
		}
		return FRotator::NormalizeAxis(HeadingYawDeg(Nose) - HeadingYawDeg(Velocity));
	}

	double SlipErrorDeg(const FFlightDriftState& State, const FVector& Velocity, const FVector& Nose, const FFlightControlParams& Control)
	{
		return FRotator::NormalizeAxis(State.Slide * SlideAngleDeg(Control) - SignedSlipDeg(Velocity, Nose));
	}

	FVector NextPathDirection(FFlightDriftState& State, const FVector& Velocity, const FVector& Nose, float Turn, const FFlightControlParams& Control, float Dt)
	{
		const double NoseElevation = ElevationDeg(Nose);
		if (!HasHeading(Velocity))
		{
			State.bSlideBroken = false;
			return UnitDirection(HeadingYawDeg(Nose) - State.Slide * SlideAngleDeg(Control), NoseElevation);
		}
		if (State.GripLossRemaining > 0.f)
		{
			State.bSlideBroken = true;
			return Velocity.GetSafeNormal();
		}

		const double GripStep = 1.0 - FMath::Exp(-FMath::Max(Control.AlignGain, 0.f) * Dt);
		double Yaw = HeadingYawDeg(Velocity) + ArcRateDeg(State, Turn, Control) * Dt;
		if (State.bSlideBroken)
		{
			const double Error = SlipErrorDeg(State, Velocity, Nose, Control);
			Yaw -= Error * GripStep;
			State.bSlideBroken = FMath::Abs(Error) >= SlideFormedErrorDeg;
		}
		const double Elevation = ElevationDeg(Velocity);
		return UnitDirection(Yaw, Elevation + (NoseElevation - Elevation) * GripStep);
	}

	double NoseYawTargetDeg(const FFlightDriftState& State, float Turn, const FVector& Velocity, const FVector& Nose, double YawRateDeg, const FFlightControlParams& Control)
	{
		const double AngleDeg = SlideAngleDeg(Control);
		double WantedRate = ArcRateDeg(State, Turn, Control) + State.SlideRate * AngleDeg;
		if (!State.bSlideBroken && HasHeading(Velocity))
		{
			WantedRate += NoseSlipGain * SlipErrorDeg(State, Velocity, Nose, Control);
		}
		const double FeedForward = State.bSlideBroken ? 0.0 : State.SlideAccel * AngleDeg;
		const double Acceleration = NoseYawRateGain * (WantedRate - YawRateDeg) + FeedForward;
		return Control.ControlInterpSpeed > UE_KINDA_SMALL_NUMBER ? YawRateDeg + Acceleration / Control.ControlInterpSpeed : WantedRate;
	}
}
