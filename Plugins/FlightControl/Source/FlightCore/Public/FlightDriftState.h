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

	/** The release boost's charge, 0-1: fills at DriftChargeRate while drifting and thrusting. */
	float Charge = 0.f;

	/** Seconds left of the release boost, s. */
	float BoostRemaining = 0.f;

	/** The release boost's power, 0-1: the charge it was granted with. */
	float BoostPower = 0.f;

	/** Seconds of lost grip left after the last hull impact, s. */
	float GripLossRemaining = 0.f;

	/** The last step's handbrake, for the held-to-released edge. */
	bool bHandbrakeHeld = false;

	/** Times bDrifting has turned on or off, counted within one Reset generation. */
	int32 DriftTransitions = 0;

	/** Release boosts started so far, counted within one Reset generation. */
	int32 BoostCount = 0;

	/** The charge the last boost was granted with; 0 before the first. */
	float LastBoostCharge = 0.f;

	/** Back to all zero / false (respawning, ResetTo): it clears the counters too. */
	void Reset();
};
