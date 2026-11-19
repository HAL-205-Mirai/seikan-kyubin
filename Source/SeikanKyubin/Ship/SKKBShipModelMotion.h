#pragma once

#include "CoreMinimal.h"

/**
 * The wing swing's numbers. MaxDeg caps the angle both ways; GainDegPerMs2 turns the reference point's acceleration
 * along the model's up axis into the wing's target angle; FrequencyHz and DampingRatio are the spring's natural
 * frequency and its share of critical damping (1 is critical, below it overshoots).
 */
struct FSKKBWingSwingParams
{
	float MaxDeg = 8.f;
	float GainDegPerMs2 = 0.f;
	float FrequencyHz = 2.f;
	float DampingRatio = 0.4f;
};

/**
 * A wing's swing under the ship's motion: a spring-damper whose target angle the model's up acceleration drives.
 * Positive is the tip up. Plain C++, no UObject: the component steps it and poses the wing with the result.
 */
struct SEIKANKYUBIN_API FSKKBWingSwing
{
	/** Degrees from level; + = the tip is up. */
	float AngleDeg = 0.f;
	/** Degrees per second, positive upward. */
	float RateDegS = 0.f;

	/** Back to level and still, for a teleport, a respawn or a fresh spawn. */
	void Reset();

	/**
	 * One step of the spring. AccelUpMs2 is the reference point's acceleration along the model's up axis, m/s^2.
	 * A Dt that is not positive or is non-finite, or a non-finite AccelUpMs2, does nothing. Dt is capped at 0.25 s
	 * and split into substeps of at most 1/120 s, and further so that each is at most 1 / (omega (1 + damping)) -
	 * the semi-implicit Euler stability bound - so the spring is stable for every frequency and damping the details
	 * panel allows. MaxDeg <= 0 keeps the wing at 0.
	 */
	void Step(float AccelUpMs2, float Dt, const FSKKBWingSwingParams& Params);

	/** The angle the spring pulls toward: clamp(-Gain * a, -Max, Max). */
	static float TargetDeg(float AccelUpMs2, const FSKKBWingSwingParams& Params);
};

/**
 * A point's acceleration from its world positions, in m/s^2. It differences positions into velocities and velocities
 * into accelerations across the intervals' midpoints, so an uneven frame does not invent acceleration, and smooths
 * the result over SmoothingS. Reset it on a teleport, a respawn or a fresh spawn, or the jump reads as a huge
 * acceleration. Plain C++, no UObject.
 */
struct SEIKANKYUBIN_API FSKKBPointAccel
{
	/** Drops the position and velocity history and the filter: the next two Steps return zero. */
	void Reset();

	/**
	 * PositionCm: the point's world position this frame; Dt: the frame time that ended at it. A Dt that is not
	 * positive or is non-finite, or a non-finite position, returns the last result and changes nothing. The first two
	 * samples after a reset produce no raw value, so the third is the first that can be non-zero.
	 */
	FVector Step(const FVector& PositionCm, float Dt);

	/** The smoothing time constant, s. */
	static constexpr float SmoothingS = 0.05f;

private:
	FVector FilteredMs2 = FVector::ZeroVector;
	FVector LastPositionCm = FVector::ZeroVector;
	FVector LastVelocityMs = FVector::ZeroVector;
	float LastDtS = 0.f;
	bool bHasPosition = false;
	bool bHasVelocity = false;
};

/** The scout's radar dish: it turns without end and tilts between two limits. Plain C++, no UObject. */
namespace SKKBDishMotion
{
	/** The yaw after TimeS at SpeedDegS, wrapped to [0, 360): a value that would round to a full turn is 0. */
	SEIKANKYUBIN_API float YawDeg(double TimeS, float SpeedDegS);

	/**
	 * The pitch as a smooth back-and-forth between MinDeg and MaxDeg over PeriodS:
	 * Min + (Max - Min)(1 - cos(2 pi t / P)) / 2. PeriodS <= 0 returns the lower limit, and MinDeg > MaxDeg is swapped.
	 */
	SEIKANKYUBIN_API float PitchDeg(double TimeS, float MinDeg, float MaxDeg, float PeriodS);
}
