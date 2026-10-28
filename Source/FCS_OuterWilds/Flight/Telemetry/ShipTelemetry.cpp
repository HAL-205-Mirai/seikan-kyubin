#include "Flight/Telemetry/ShipTelemetry.h"

#include "Flight/Control/FlightMath.h"

namespace ShipTelemetry
{
	void SplitVelocity(const FVector& VelocityCmS, float& OutSpeedMs, float& OutHSpeedMs, float& OutVSpeedMs)
	{
		OutSpeedMs = static_cast<float>(VelocityCmS.Size() / FlightMath::CmPerMeter);
		OutHSpeedMs = static_cast<float>(VelocityCmS.Size2D() / FlightMath::CmPerMeter);
		OutVSpeedMs = static_cast<float>(VelocityCmS.Z / FlightMath::CmPerMeter);
	}

	float AltitudeFromTrace(float TraceDistanceCm, const FShipFlightParams& P)
	{
		return FMath::Max(0.f, TraceDistanceCm / FlightMath::CmPerMeter - P.GroundClearance);
	}
}
