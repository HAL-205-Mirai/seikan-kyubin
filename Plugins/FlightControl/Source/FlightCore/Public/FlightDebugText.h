#pragma once

#include "CoreMinimal.h"
#include "FlightTelemetry.h"

/**
 * The test map's debug panel: the ship's telemetry, transform and velocity as plain text lines with fixed formats,
 * so AFlightDebugHUD only has to lay them out.
 */
namespace FlightDebugText
{
	/** Ten lines: speed, position, rotation, velocity, rates, throttle, model, free look, ground, device. */
	FLIGHTCORE_API TArray<FString> Lines(const FFlightTelemetry& T, const FVector& LocationCm, const FRotator& Rotation, const FVector& VelocityCmS);
}
