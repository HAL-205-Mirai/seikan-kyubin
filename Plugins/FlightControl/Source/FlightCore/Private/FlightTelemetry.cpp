#include "FlightTelemetry.h"

#include "FlightCoreMath.h"

namespace FlightTelemetry
{
	void SplitVelocity(const FVector& VelocityCmS, float& OutSpeedMs, float& OutHSpeedMs, float& OutVSpeedMs)
	{
		OutSpeedMs = static_cast<float>(VelocityCmS.Size() / FlightCoreMath::CmPerMeter);
		OutHSpeedMs = static_cast<float>(VelocityCmS.Size2D() / FlightCoreMath::CmPerMeter);
		OutVSpeedMs = static_cast<float>(VelocityCmS.Z / FlightCoreMath::CmPerMeter);
	}

	float AltitudeFromTrace(float TraceDistanceCm, const FFlightBodyParams& P)
	{
		return FMath::Max(0.f, TraceDistanceCm / FlightCoreMath::CmPerMeter - P.GroundClearance);
	}

	float HeadingDeg(const FVector& Forward, float PreviousHeadingDeg)
	{
		// A forward with a NaN or infinite component has no heading (ContainsNaN tests for both). Check it first: the
		// compare below is not reliable for NaN, because the optimiser may take its "nearly vertical" branch and return
		// the previous heading for it.
		if (Forward.ContainsNaN())
		{
			return 0.f;
		}
		// The display shows the heading as long as it is defined, so it gives up only at a flat length of 0.01 (squared
		// 1e-4). The flight law's MinFlatNoseSq (1e-2, FlightControlMath.cpp) is looser on purpose: it decides when there
		// is no heading to turn with, and that needs a clearer nose than a compass reading does.
		if (FVector(Forward.X, Forward.Y, 0.0).SizeSquared() <= 1.0e-4)
		{
			return PreviousHeadingDeg;
		}
		double Heading = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
		Heading = FMath::Fmod(Heading, 360.0);
		if (Heading < 0.0)
		{
			Heading += 360.0;
		}
		// Cast first: a tiny negative angle can round up to exactly 360 in float, and the range is [0, 360). Negative zero
		// (a forward of (1, -0, 0)) fails "> 0" and gives +0, so the HUD never prints "-0". A NaN or infinite forward
		// never gets here: ContainsNaN returned 0 for it above.
		const float Result = static_cast<float>(Heading);
		return (!(Result > 0.f) || Result >= 360.f) ? 0.f : Result;
	}
}
