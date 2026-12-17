#pragma once

#include "CoreMinimal.h"

struct FFlightTelemetry;
class USKKBShipTuning;

/**
 * The drive's input for one frame: the flight state the exhaust's ramps read, and whether the ship is riding an
 * expressway (the rainbow's second condition). InputFrom fills it from the ship's flight telemetry.
 */
struct FSKKBExhaustInput
{
	/** The trigger pull, 0..1; out-of-range values are clamped when the drive uses them. */
	float Throttle = 0.f;
	bool bAfterburner = false;
	/** The drift release boost's seconds left, s; the boost is over when this is 0 or less. */
	float BoostRemaining = 0.f;
	/** The running drift boost's charge, 0-1. */
	float BoostPower = 0.f;
	float SpeedMs = 0.f;
	/** The ship is riding an expressway. */
	bool bRiding = false;
};

/** The exhaust's smoothed levels and its discrete shape step, as the flame component samples them. */
struct FSKKBExhaustLevels
{
	/** The throttle ramp, 0..1. */
	float Throttle = 0.f;
	/** The burner ramp, 0..1: the afterburner, or the drift boost. */
	float Burner = 0.f;
	/** The afterburner alone, 0..1: it picks the burner colours, a drift boost leaves it at 0. */
	float AfterburnerMix = 0.f;
	/** The rainbow's mix, 0..1. */
	float WarpMix = 0.f;
	/** The rainbow's hue phase, 0..1. */
	float WarpPhase = 0.f;
	/** The shape re-roll counter; the piece roll is seeded by this value. */
	uint32 Step = 0;
	/** The flame motion's clock, s; it runs whenever the drive advances. */
	double MotionTimeS = 0.0;

	/** The throttle the flame is drawn at: the greater of the throttle and burner ramps (the prototype's effThH). */
	float EffTh() const { return FMath::Max(Throttle, Burner); }

	/** The prototype's powerInfo.level: EffTh plus 0.35 times the burner, 0..1.35. */
	float EffLevel() const { return EffTh() + 0.35f * Burner; }

	/** The prototype's offFade: smoothstep(0, 0.14, EffTh), so the flame fades out just above rest. */
	float OffFade() const { return FMath::SmoothStep(0.f, 0.14f, EffTh()); }
};

/**
 * The exhaust's drive, ported from Candidate H (PORTING-H.md sections 3 and 9): the throttle, burner and warp ramps,
 * the warp's conditions, the rainbow's phase and the 30 Hz shape step. It owns the smoothed state; Advance is called
 * once a frame with the flight telemetry's input, and Reset returns the flame to rest on a pawn reset without losing
 * the step counter, the motion clock or the fractional period it carries. Pure logic, no engine world and no rendering.
 */
struct SEIKANKYUBIN_API FSKKBExhaustDrive
{
	/** The drive's input from the ship's telemetry; bRiding is the expressway's ride state (the caller tests it). */
	static FSKKBExhaustInput InputFrom(const FFlightTelemetry& Telemetry, bool bRiding);

	/**
	 * Advances the ramps, the warp phase, the motion clock and the step counter by DeltaSeconds, and returns the
	 * levels. A step of 0 or less, or one that is not finite, changes nothing (the prototype's frozen case). Inputs
	 * outside 0..1 are clamped.
	 */
	const FSKKBExhaustLevels& Advance(const FSKKBExhaustInput& Input, float DeltaSeconds, const USKKBShipTuning& Tuning);

	/**
	 * Returns the flame to rest: Throttle, Burner, AfterburnerMix and WarpMix to 0. Step, WarpPhase, MotionTimeS and the step
	 * remainder stay, so a reset in mid-burn goes dark at once but the shape cadence carries on where it was.
	 */
	void Reset();

	const FSKKBExhaustLevels& GetLevels() const { return Levels; }

private:
	/** The smoothed levels this drive last returned. */
	FSKKBExhaustLevels Levels;

	/** The seconds accumulated toward the next shape step, kept in double across a reset. */
	double StepRemainderS = 0.0;
};
