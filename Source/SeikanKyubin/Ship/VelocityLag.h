#pragma once

#include "CoreMinimal.h"

/**
 * How far something a ship carries is off its place, from how the ship's velocity has changed: behind a ship that speeds
 * up, ahead of one that slows, on its place at a steady velocity. It never reads the ship's location: the body moves in
 * whole physics steps, which a frame's time does not match, so chasing the location twitches at speed.
 */
struct FVelocityLag
{
	/**
	 * Moves the lagged velocity one step toward Velocity and returns the offset from the place, in Velocity's frame, in cm.
	 * Pass the velocity in the ship's own frame: a turn then changes nothing, a change of speed or a side slip does.
	 */
	FVector Step(const FVector& Velocity, const float LagS, const float DeltaSeconds)
	{
		if (!LaggedVelocity || LagS <= 0.f)
		{
			LaggedVelocity = Velocity;
			return FVector::ZeroVector;
		}
		*LaggedVelocity += (Velocity - *LaggedVelocity) * (1.f - FMath::Exp(-DeltaSeconds / LagS));
		return (*LaggedVelocity - Velocity) * LagS;
	}

	/** Unset until the first step, which starts on the place. */
	TOptional<FVector> LaggedVelocity;
};
