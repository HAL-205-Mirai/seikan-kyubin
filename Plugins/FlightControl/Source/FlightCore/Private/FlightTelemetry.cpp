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
		// A tiny negative angle can round up to exactly 360 here; the range is [0, 360).
		if (Heading >= 360.0)
		{
			Heading = 0.0;
		}
		return static_cast<float>(Heading);
	}
}
