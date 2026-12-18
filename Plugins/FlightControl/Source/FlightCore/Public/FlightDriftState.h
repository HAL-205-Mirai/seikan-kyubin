#pragma once

#include "CoreMinimal.h"

/**
 * The drift's step-to-step state, all on the physics thread: whether the ship is in the drift mode and which side, the
 * charge a released handbrake boosts with, and how much of the boost and lost grip is left. Plain C++, no UObjects.
 */
struct FLIGHTCORE_API FFlightDriftState
{
	/** The ship is in the drift mode: exactly Direction != 0. */
	bool bDrifting = false;

	/** Seconds of drift charged (in the drift mode with grip), capped at DriftChargeLevels x seconds per level. */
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

	/** 0 = not in the drift mode, +1 = drifting right, -1 = drifting left. */
	int32 Direction = 0;

	/** The commanded slide, -1 to 1: it sweeps to Direction and passes 0 during a switch. */
	float Slide = 0.f;

	/** The slide's rate, 1/s. */
	float SlideRate = 0.f;

	/** The slide's acceleration this step, 1/s^2, within the slide's acceleration bound; the nose's feed-forward. */
	float SlideAccel = 0.f;

	/** A knock broke the slide and it has not formed again. */
	bool bSlideBroken = false;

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
