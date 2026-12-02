#pragma once

#include "CoreMinimal.h"
#include "ScoreComboParams.generated.h"

/** Which trick produced a score event. */
UENUM(BlueprintType)
enum class ESKKBScoreEventKind : uint8
{
	NearMiss,
	SharpTurn,
	Drift,
	Delivery
};

/** Why a combo was settled. */
UENUM(BlueprintType)
enum class ESKKBSettleKind : uint8
{
	Auto,
	Interrupt,
	MatchEnd
};

/** One event type's payout and combo behaviour. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBScoreEventParams
{
	GENERATED_BODY()

	/** Points added to the pool and energy by one event. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float BasePoints = 0.f;

	/** Combo multiplier added by one event, dimensionless. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float MultStep = 0.f;

	/** Whether one event resets the combo window to ComboWindowSeconds. */
	UPROPERTY(EditAnywhere)
	bool bRefreshesWindow = true;

	FSKKBScoreEventParams() = default;

	FSKKBScoreEventParams(float InBasePoints, float InMultStep, bool bInRefreshesWindow)
		: BasePoints(InBasePoints)
		, MultStep(InMultStep)
		, bRefreshesWindow(bInRefreshesWindow)
	{
	}
};

/** Every number of the score and combo rules, authored in metres, m/s, degrees and seconds. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBScoreParams
{
	GENERATED_BODY()

	/** Time after the last event before the combo settles by itself, seconds. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float ComboWindowSeconds = 3.f;

	/** Highest combo multiplier, dimensionless. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "1"))
	float MultMax = 5.f;

	/** Energy held at most, energy points. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float EnergyMax = 1000.f;

	/** Energy spent per second while burning, energy points/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float AfterburnerEnergyCost = 110.f;

	/** Flight rate at the move tier, points/s (also energy points/s when not burning). */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float RateMove = 5.f;

	/** Flight rate at the mid tier, points/s (also energy points/s when not burning). */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float RateMid = 15.f;

	/** Flight rate at the high tier, points/s (also energy points/s when not burning). */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float RateHigh = 40.f;

	/** Flight rate at the burn tier, points/s (also energy points/s when not burning). */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float RateBurn = 60.f;

	/** Lowest speed of the move tier, m/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SpeedMoveMin = 5.f;

	/** Lowest speed of the mid tier, m/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SpeedMid = 50.f;

	/** Lowest speed of the high tier, m/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SpeedHigh = 80.f;

	/** Lowest speed of the burn tier, m/s; reads speed only, never bBurning. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SpeedBurnTier = 95.f;

	/** Near miss: points, multiplier step and window refresh. */
	UPROPERTY(EditAnywhere)
	FSKKBScoreEventParams NearMiss{ 200.f, 0.25f, true };

	/** Near miss while burning, points. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float NearMissBurnBase = 300.f;

	/** Sharp turn: points, multiplier step and window refresh. */
	UPROPERTY(EditAnywhere)
	FSKKBScoreEventParams SharpTurn{ 100.f, 0.25f, true };

	/** Drift: BasePoints is points per second of drift, plus its multiplier step and window refresh. */
	UPROPERTY(EditAnywhere)
	FSKKBScoreEventParams Drift{ 50.f, 0.25f, true };

	/** Delivery: BasePoints is points times the chain count n, plus its multiplier step and window refresh. */
	UPROPERTY(EditAnywhere)
	FSKKBScoreEventParams Delivery{ 400.f, 0.5f, true };

	/** Multiplies a delivery's base points when its cargo's rule failed (冷凍便 kept too slow), factor. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "1"))
	float DeliveryRuleFailedScale = 0.5f;

	/** Multiplies the base points for a delivery completed by a gate shot. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float GateDeliveryScoreScale = 2.f;

	/** Surface distance of the near-miss band, metres. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float NearMissClearanceM = 3.f;

	/** The band must open to this multiple of NearMissClearanceM before a body can score again, factor. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float NearMissRearmScale = 1.5f;

	/** Lowest speed for a near miss, m/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float NearMissMinSpeed = 30.f;

	/** Turn angle a sharp turn needs, degrees. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SharpTurnAngleDeg = 30.f;

	/** Lowest turn rate ratio for a sharp turn, ratio of the reachable rate. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SharpTurnRateRatio = 0.75f;

	/** Lowest speed for a sharp turn, m/s. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SharpTurnMinSpeed = 10.f;

	/** Wait after a sharp turn before the next one, seconds. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float SharpTurnCooldownSeconds = 0.6f;

	/** Time with no planet contact before a contact counts as new, seconds. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float PlanetContactRearmSeconds = 0.35f;

	/** Share of the pool paid out by an interrupt settle, fraction 0..1. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "1"))
	float InterruptPayoutRatio = 1.f;
};
