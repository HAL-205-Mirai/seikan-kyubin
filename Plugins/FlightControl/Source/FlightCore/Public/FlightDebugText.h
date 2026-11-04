#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightTelemetry.h"

/** One line of the test map's debug panel: its text and the colour the HUD draws it in. */
struct FLIGHTCORE_API FFlightDebugLine
{
	FString Text;
	FColor Color = FColor::White;
};

/**
 * The test map's debug panel: the ship's telemetry, transform and velocity as plain text lines with fixed formats,
 * so AFlightDebugHUD only has to lay them out.
 */
namespace FlightDebugText
{
	/** Eleven lines: speed, position, rotation, velocity, rates, throttle, model, drift, free look, ground, device. */
	FLIGHTCORE_API TArray<FFlightDebugLine> Lines(const FFlightTelemetry& T, const FFlightBodyParams& P, const FVector& LocationCm, const FRotator& Rotation, const FVector& VelocityCmS);

	/** A ten-cell bar: a '|' per filled tenth (rounded), the rest '.', the fraction clamped to 0-1. */
	FLIGHTCORE_API FString Bar(float Fraction);
}
