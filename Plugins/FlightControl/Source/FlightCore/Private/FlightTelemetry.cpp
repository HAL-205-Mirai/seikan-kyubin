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
}
