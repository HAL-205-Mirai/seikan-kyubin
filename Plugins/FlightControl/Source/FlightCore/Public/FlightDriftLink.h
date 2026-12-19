#pragma once

#include "CoreMinimal.h"
#include "FlightDriftState.h"

/**
 * The game-thread side of the drift's thread hand-off, written under the pawn's lock: flight resets and grip-loss
 * seconds waiting for the physics thread. The pawn holds one next to its snapshot.
 */
struct FFlightDriftRequests
{
	/** The flight generation the physics thread owes the state; every RequestReset bumps it. */
	uint32 Generation = 0;

	/** Grip-loss seconds the next BeginStep merges in, s; 0 when nothing is pending. */
	float PendingGripLossSeconds = 0.f;
};

/** The physics-thread side of the hand-off: the latest post-step drift state, read by the game thread. */
struct FFlightDriftSnapshot
{
	/** A copy of the post-step state (the physics thread keeps its own). */
	FFlightDriftState State;

	/** The generation the state belongs to; a reporter of another generation ignores it. */
	uint32 Generation = 0;

	/**
	 * The drift's full-slide arc rate for the step's stick (FlightDriftMode::TargetArcRateDeg), deg/s, + = right; the
	 * chase camera's look-ahead reads it.
	 */
	float TargetArcRateDegS = 0.f;
};

/** One drift or boost event for the pawn's delegates. */
struct FFlightDriftEvent
{
	/** True for a boost granted by releasing the handbrake. */
	bool bIsBoost = false;

	/** The drift state after that edge; false and unused on boost events. */
	bool bDrifting = false;

	/** The boost's charge level, 1-3 (LastBoostLevel); only meaningful on boost events. */
	int32 Level = 0;
};

/**
 * The game thread's drift bookkeeping: replays each same-generation snapshot into ordered drift and boost events and
 * keeps the latest charge, boost seconds and boost power for the pawn's HUD. Game thread only, used without the
 * pawn's lock: the pawn copies the snapshot out under the lock first (only the requests and the snapshot are locked).
 */
struct FLIGHTCORE_API FFlightDriftReporter
{
	/** The flight generation this reporter plays; starts at 0, matching a fresh FFlightDriftRequests. */
	uint32 Generation = 0;

	/** The reported drift state: what the transitions seen so far have been played into. */
	bool bDrifting = false;

	/** How many of the state's DriftTransitions have already been turned into events. */
	int32 SeenTransitions = 0;

	/** How many boosts have already been turned into a boost event. */
	int32 SeenBoosts = 0;

	/** The latest charged drift seconds of this generation's snapshots (for the pawn's HUD telemetry). */
	float ChargeSeconds = 0.f;

	/** The latest drift slide, -1 to 1: + = right, 0 outside the drift mode and while the sides switch. */
	float Slide = 0.f;

	/** The latest boost seconds left, s. */
	float BoostRemaining = 0.f;

	/** The latest boost power, 0-1. */
	float BoostPower = 0.f;

	/** Follows a new flight generation: clears the reported drift, the seen counters and the telemetry. */
	void Reset(uint32 NewGeneration);

	/**
	 * Plays a snapshot into Out: one drift event per unseen transition (alternating from the reported state), then one
	 * boost event with LastBoostLevel when BoostCount passed SeenBoosts. A snapshot of another generation does
	 * nothing. Bookkeeping updates before returning, so a callback that re-enters sees a consistent state.
	 */
	void Collect(const FFlightDriftSnapshot& Snap, TArray<FFlightDriftEvent>& Out);
};

/** The drift requests / steps / snapshot plumbing between the game thread and the physics thread. */
namespace FlightDriftLink
{
	/**
	 * Asks the physics thread for lost grip: merges by max into the pending seconds; a value that is not finite or
	 * ≤ 0 is ignored. Callers hold the pawn's lock.
	 */
	FLIGHTCORE_API void RequestGripLoss(FFlightDriftRequests& R, float Seconds);

	/**
	 * Starts a new flight generation and drops the pending grip loss: a contact or suspension from before the reset
	 * does not survive it. Returns the new generation. Callers hold the pawn's lock.
	 */
	FLIGHTCORE_API uint32 RequestReset(FFlightDriftRequests& R);

	/**
	 * Physics thread: adopts a new generation (zeroing the state) before merging the pending grip loss, so a
	 * suspension requested after the reset survives it; clears what it consumed.
	 */
	FLIGHTCORE_API void BeginStep(FFlightDriftState& S, uint32& StateGeneration, FFlightDriftRequests& R);

	/**
	 * Physics thread: copies the post-step state, its generation and the step's full-slide arc rate into the game
	 * thread's snapshot.
	 */
	FLIGHTCORE_API void EndStep(const FFlightDriftState& S, uint32 StateGeneration, FFlightDriftSnapshot& Out, float TargetArcRateDegS = 0.f);
}
