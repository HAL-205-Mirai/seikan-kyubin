#pragma once

#include "CoreMinimal.h"

/**
 * The drift's step-to-step state, all on the physics thread: whether the ship is drifting, the charge a released
 * handbrake boosts with, and how much of the boost and lost grip is left. Plain C++, no UObjects.
 */
struct FLIGHTCORE_API FFlightDriftState
{
	/** The handbrake has the ship drifting: fast enough over DriftMinSpeed and slipping at least DriftMinSlip. */
	bool bDrifting = false;

	/** Seconds of drift charged (handbrake held, drifting, thrusting), capped at DriftChargeLevels x seconds per level. */
	float ChargeSeconds = 0.f;

	/** Seconds left of the release boost, s. */
	float BoostRemaining = 0.f;

	/** The release boost's power, 0-1: the charge level it was granted with / DriftChargeLevels. */
	float BoostPower = 0.f;

	/** Seconds of lost grip left after the last hull impact, s. */
	float GripLossRemaining = 0.f;

	/** The last step's handbrake, for the held-to-released edge. */
	bool bHandbrakeHeld = false;

	/** Times bDrifting has turned on or off, counted within one Reset generation. */
	int32 DriftTransitions = 0;

	/** Release boosts started so far, counted within one Reset generation. */
	int32 BoostCount = 0;

	/** The charge level the last boost was granted with; 0 before the first. */
	int32 LastBoostLevel = 0;

	/**
	 * A released carry's glide, m/s^2: while it is above 0 and the speed is above the cap, the speed falls to the cap at
	 * max(this, Deceleration) with or without thrust. Back to 0 once the speed is at or below the cap, under a speed
	 * hold, or in the backward split.
	 */
	float OverCapGlideRateMs2 = 0.f;

	/** Back to all zero / false (respawning, ResetTo): it clears the counters too. */
	void Reset();
};

/** Charge level and fraction from the charged seconds; both floor the seconds per level at MinDriftSecondsPerLevel. */
namespace FlightDriftCharge
{
	/** Whole levels reached, 0 to DriftChargeLevels. */
	FLIGHTCORE_API int32 Level(float ChargeSeconds, float SecondsPerLevel);

	/** ChargeSeconds / (DriftChargeLevels x SecondsPerLevel), 0-1. */
	FLIGHTCORE_API float Fraction(float ChargeSeconds, float SecondsPerLevel);
}
