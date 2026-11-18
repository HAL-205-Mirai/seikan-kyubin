#include "Ship/SKKBShipModelMotion.h"

namespace
{
	/** The spring integrates at most a 1/120 s substep, and at most a 0.25 s step, so a hitch cannot blow it up. */
	constexpr double ShipModelMotionSubstepsPerSecond = 120.0;
	constexpr double ShipModelMotionMaxStepS = 0.25;
}

void FSKKBWingSwing::Reset()
{
	AngleDeg = 0.f;
	RateDegS = 0.f;
}

float FSKKBWingSwing::TargetDeg(const float AccelUpMs2, const FSKKBWingSwingParams& Params)
{
	if (Params.MaxDeg <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(-Params.GainDegPerMs2 * AccelUpMs2, -Params.MaxDeg, Params.MaxDeg);
}

void FSKKBWingSwing::Step(const float AccelUpMs2, const float Dt, const FSKKBWingSwingParams& Params)
{
	if (Dt <= 0.f)
	{
		return;
	}

	if (Params.MaxDeg <= 0.f)
	{
		Reset();
		return;
	}

	const double StepDtS = FMath::Min(static_cast<double>(Dt), ShipModelMotionMaxStepS);
	// A 1/60 s frame is 2.0000001 substeps in float; the slack keeps it at two rather than three.
	const int32 Substeps = FMath::Max(1, FMath::CeilToInt32(StepDtS * ShipModelMotionSubstepsPerSecond - 1e-4));
	const double SubstepS = StepDtS / Substeps;

	const double Omega = 2.0 * UE_DOUBLE_PI * static_cast<double>(Params.FrequencyHz);
	const double Damping = 2.0 * static_cast<double>(Params.DampingRatio) * Omega;
	const double Target = static_cast<double>(TargetDeg(AccelUpMs2, Params));
	const double MaxAngle = static_cast<double>(Params.MaxDeg);

	double Angle = AngleDeg;
	double Rate = RateDegS;
	for (int32 Substep = 0; Substep < Substeps; ++Substep)
	{
		// Semi-implicit Euler: the rate first, then the angle from the new rate.
		Rate += (Omega * Omega * (Target - Angle) - Damping * Rate) * SubstepS;
		Angle += Rate * SubstepS;

		// The angle never leaves the limit; a clamp that stops the rate outward leaves it nothing left to push with.
		if (Angle > MaxAngle)
		{
			Angle = MaxAngle;
			if (Rate > 0.0)
			{
				Rate = 0.0;
			}
		}
		else if (Angle < -MaxAngle)
		{
			Angle = -MaxAngle;
			if (Rate < 0.0)
			{
				Rate = 0.0;
			}
		}
	}

	AngleDeg = static_cast<float>(Angle);
	RateDegS = static_cast<float>(Rate);
}

void FSKKBPointAccel::Reset()
{
	FilteredMs2 = FVector::ZeroVector;
	LastPositionCm = FVector::ZeroVector;
	LastVelocityMs = FVector::ZeroVector;
	LastDtS = 0.f;
	bHasPosition = false;
	bHasVelocity = false;
}

FVector FSKKBPointAccel::Step(const FVector& PositionCm, const float Dt)
{
	if (Dt <= 0.f)
	{
		return FilteredMs2;
	}

	if (!bHasPosition)
	{
		LastPositionCm = PositionCm;
		LastDtS = Dt;
		bHasPosition = true;
		return FilteredMs2;
	}

	const double DtS = static_cast<double>(Dt);
	const FVector VelocityMs = (PositionCm - LastPositionCm) / DtS / 100.0;
	const double PreviousDtS = static_cast<double>(LastDtS);
	LastPositionCm = PositionCm;
	LastDtS = Dt;

	if (!bHasVelocity)
	{
		LastVelocityMs = VelocityMs;
		bHasVelocity = true;
		return FilteredMs2;
	}

	// Both velocities belong to their intervals' midpoints; the time between those midpoints is the mean of the two
	// frame times, which is what keeps an uneven frame from reading as acceleration.
	const double MidDtS = (DtS + PreviousDtS) * 0.5;
	const FVector RawMs2 = MidDtS > 0.0 ? (VelocityMs - LastVelocityMs) / MidDtS : FVector::ZeroVector;
	LastVelocityMs = VelocityMs;

	const double Alpha = 1.0 - FMath::Exp(-DtS / static_cast<double>(SmoothingS));
	FilteredMs2 += (RawMs2 - FilteredMs2) * Alpha;
	return FilteredMs2;
}

float SKKBDishMotion::YawDeg(const double TimeS, const float SpeedDegS)
{
	double Yaw = FMath::Fmod(TimeS * static_cast<double>(SpeedDegS), 360.0);
	if (Yaw < 0.0)
	{
		Yaw += 360.0;
	}
	return static_cast<float>(Yaw);
}

float SKKBDishMotion::PitchDeg(const double TimeS, const float MinDeg, const float MaxDeg, const float PeriodS)
{
	const float LowDeg = FMath::Min(MinDeg, MaxDeg);
	const float HighDeg = FMath::Max(MinDeg, MaxDeg);
	if (PeriodS <= 0.f)
	{
		return LowDeg;
	}

	const double Phase = 2.0 * UE_DOUBLE_PI * TimeS / static_cast<double>(PeriodS);
	const double Share = (1.0 - FMath::Cos(Phase)) * 0.5;
	return LowDeg + (HighDeg - LowDeg) * static_cast<float>(Share);
}
