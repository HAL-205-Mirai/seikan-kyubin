#pragma once

#include "CoreMinimal.h"
#include "Score/ScoreComboParams.h"

/** One body the near-miss check can score, in rules units: position and radius in metres. */
struct FScoreBody
{
	int32 Id = 0;
	FVector PositionM = FVector::ZeroVector;
	float RadiusM = 0.f;

	/**
	 * True for a body the ship can break: its near miss is held until the ship leaves the near-miss band and is paid
	 * only if the body did not break meanwhile (FScoreStepInput::BrokenBodyIds).
	 */
	bool bDeferNearMiss = false;
};

/** Everything one rules step reads, in metres, m/s, degrees and seconds. */
struct FScoreStepInput
{
	FVector FromM = FVector::ZeroVector;
	FVector ToM = FVector::ZeroVector;
	/** False: this step's movement is a jump, skip the geometric near-miss check. */
	bool bSweepValid = true;
	float ShipRadiusM = 1.f;
	float SpeedMs = 0.f;
	bool bBurning = false;
	bool bDrifting = false;
	float TurnAmountDeg = 0.f;
	float TurnRateRatio = 0.f;
	int32 Deliveries = 0;
	bool bPlanetHit = false;
	TArrayView<const FScoreBody> Bodies;
	/** Bodies touched this step. */
	TArrayView<const int32> LatchBodyIds;
	/** Bodies that are broken, whether or not they are still in Bodies: a held near miss of one of them is dropped. */
	TSet<int32> BrokenBodyIds;
};

/** One score event the HUD can show, with the pool and multiplier right after it. */
struct FScoreEvent
{
	ESKKBScoreEventKind Kind = ESKKBScoreEventKind::NearMiss;
	FString Label;
	float Base = 0.f;
	float MultStep = 0.f;
	int32 Chain = 0;
	double PoolAfter = 0.0;
	float MultAfter = 1.f;
};

/** One payout of a combo. */
struct FScoreSettle
{
	ESKKBSettleKind Kind = ESKKBSettleKind::Auto;
	double Score = 0.0;

	/** The pool the payout was computed from, before the settle cleared it. */
	double PoolBefore = 0.0;

	/** The multiplier the payout was computed from, before the settle reset it. */
	float MultBefore = 1.f;
};

/** What one rules step produced. */
struct FScoreFrame
{
	TArray<FScoreEvent> Events;
	TArray<FScoreSettle> Settles;
	bool bWindowRefreshed = false;
};

/** A near miss earned by a body that can break, waiting for the ship to leave the band to see whether it does. */
struct FScoreHeldNearMiss
{
	int32 BodyId = 0;
	/** The afterburner state when it was earned: the base and the label it pays follow it, not the paying step's. */
	bool bBurning = false;
};

/** The combo's whole mutable state. Plain data, so the rules need no UObject. */
struct FScoreComboState
{
	double TotalScore = 0.0;
	double Energy = 0.0;
	double Pool = 0.0;
	float Mult = 1.f;
	float ComboTimer = 0.f;
	bool bComboActive = false;
	int32 ChainCount = 0;
	float DriftSeconds = 0.f;
	bool bDriftActive = false;
	float SharpTurnAccumDeg = 0.f;
	float SharpTurnCooldown = 0.f;
	TSet<int32> LatchedBodyIds;
	/** Near misses of breakable bodies, earned on earlier steps and not yet paid or dropped. */
	TArray<FScoreHeldNearMiss> HeldNearMisses;
};

/**
 * The score and combo rules, a port of the prototype's scoring.ts. Pure functions over plain data: no UObject,
 * world or HUD type, so the rules run and test without an engine world.
 */
namespace ScoreCombo
{
	/** One step in the order of 04 §4.4. Dt <= 0 returns an empty frame and changes nothing. */
	SEIKANKYUBIN_API FScoreFrame Step(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
		const FSKKBScoreParams& Params);

	/** Pays out an open combo. Nothing when the combo is closed. */
	SEIKANKYUBIN_API TOptional<FScoreSettle> Settle(FScoreComboState& State, ESKKBSettleKind Kind,
		const FSKKBScoreParams& Params);

	/** Development hook: applies one event outside a step, as the console commands need. */
	SEIKANKYUBIN_API FScoreEvent EmitForDebug(FScoreComboState& State, ESKKBScoreEventKind Kind,
		bool bBurning, const FSKKBScoreParams& Params);

	/** Restores every field to its default, including the latch set and the held near misses. */
	SEIKANKYUBIN_API void Reset(FScoreComboState& State);

	/** Flight points per second at SpeedMs; reads speed only, never bBurning. */
	SEIKANKYUBIN_API float FlightRate(float SpeedMs, const FSKKBScoreParams& Params);

	// Shared with the near-miss detector.

	/** HUD text for one event kind; burning only changes a near miss. */
	SEIKANKYUBIN_API FString LabelFor(ESKKBScoreEventKind Kind, bool bBurning);

	/** The one place an event changes the state and appends to the frame. */
	SEIKANKYUBIN_API void ApplyEvent(FScoreComboState& State, FScoreFrame& Frame,
		ESKKBScoreEventKind Kind, const FString& Label, float Base,
		const FSKKBScoreEventParams& EventParams, int32 Chain, const FSKKBScoreParams& Params);

	/**
	 * Geometric near-miss check. It first settles the near misses held from earlier steps: one whose body is in
	 * Input.BrokenBodyIds is dropped; one whose body is gone from Input.Bodies, or whose path this step is out of the
	 * band, pays at the burn state it was earned at; the rest stay held (a step that skips the sweep holds them too). It
	 * then detects this step's: a qualifying body with bDeferNearMiss is latched and held instead of paid. A ship that
	 * stays inside the band never pays a held near miss. Defined in ScoreNearMiss.cpp.
	 */
	SEIKANKYUBIN_API void DetectNearMiss(FScoreComboState& State, const FScoreStepInput& Input,
		const FSKKBScoreParams& Params, FScoreFrame& Frame);
}
