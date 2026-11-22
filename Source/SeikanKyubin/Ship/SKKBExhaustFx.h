#pragma once

#include "CoreMinimal.h"

struct FFlightTelemetry;
class USKKBShipTuning;

/** The engine exhaust's bounds (#74). */
namespace SKKBExhaust
{
	/**
	 * The most motes a steady spawn rate keeps alive: the system's asset cap is 1000 particles, and 900 leaves room so
	 * a settled exhaust stays under it. A live lifetime edit can briefly overshoot, because particles keep the lifetime
	 * they were born with; the asset's cap still holds.
	 */
	inline constexpr float MaxLiveMotes = 900.f;

	/** New haze sprites a second while the haze bends anything (HazeStrength > 0); none otherwise. */
	inline constexpr float HazeSpritesPerSecond = 40.f;

	/** A haze sprite's life, s: in that time it travels the frame's HazeLengthM out of the nozzle. */
	inline constexpr float HazeLifetimeS = 0.5f;

	/**
	 * How far the nozzle's halo sits behind the ExhaustNozzle point, out along the exhaust, cm. The halo keeps the depth
	 * test, so a quad inside the engine housing is cut along a hard line: the scout's housing rim reaches 7.15 cm behind
	 * the point within the halo's footprint (measured in PIE), and 10 cm clears it.
	 */
	inline constexpr float HaloBackOffsetCm = 10.f;
}

/** What the engine exhaust reads in one step. */
struct FSKKBExhaustInput
{
	/** The trigger pull after the deadzone; values outside 0..1 are clamped. */
	float Throttle = 0.f;

	/** The afterburner is lit: the burner target is 1. */
	bool bAfterburner = false;

	/** The release boost's seconds left, s: above 0 the burner target is at least BoostPower. */
	float BoostRemainingS = 0.f;

	/** The running release boost's charge, 0..1. */
	float BoostPower = 0.f;

	/** The step's time, s; 0 or less returns the last frame unchanged. */
	float Dt = 0.f;
};

/** What the engine exhaust asks of its materials and its mote system in one step. */
struct FSKKBExhaustFrame
{
	/**
	 * Any of ThrustLevel, BurnerLevel, PlumeThrustLevel or PlumeBurnerLevel above 0: the motes, the haze or the plume
	 * are on. The nozzle's glow is always drawn.
	 */
	bool bLit = false;

	/** The thrust level of the motes and the haze, 0..1, ramped at ExhaustRiseS and ExhaustFallS. */
	float ThrustLevel = 0.f;

	/** The burner level of the motes and the haze, 0..1, ramped like ThrustLevel; also the motes' Burner. */
	float BurnerLevel = 0.f;

	/**
	 * The plume's own thrust level, 0..1: the same target, ramped at ExhaustRiseS and ExhaustPlumeFallS. It starts
	 * falling on the same input drop as the motes' level, only over a longer time, so it is still fading when theirs
	 * reaches 0.
	 */
	float PlumeThrustLevel = 0.f;

	/** The plume's own burner level, 0..1, ramped like PlumeThrustLevel; also the plume's Burner. */
	float PlumeBurnerLevel = 0.f;

	/** The nozzle's own thrust level, 0..1: the same target, ramped at ExhaustNozzleRiseS and ExhaustNozzleFallS. */
	float NozzleThrustLevel = 0.f;

	/** The nozzle's own burner level, 0..1, ramped like NozzleThrustLevel; it also shifts the nozzle's colour. */
	float NozzleBurnerLevel = 0.f;

	/**
	 * The nozzle's brightness: ExhaustNozzleIdleIntensity at rest, GlowThrusterIntensity at full thrust and
	 * ExhaustNozzleBurnerIntensity at full burner, at the nozzle's own levels.
	 */
	float NozzleIntensity = 0.f;

	/** How strongly the haze's sprites bend the view behind the nozzle at the two levels, 0-1; above 0 they spawn. */
	float HazeStrength = 0.f;

	/** How far behind the nozzle the haze travels in one sprite's life at the two levels, m. */
	float HazeLengthM = 0.f;

	/** A haze sprite's full-grown diameter at the two levels, m. */
	float HazeWidthM = 0.f;

	/** New motes a second at the two levels, capped at MaxLiveMotes / max(ExhaustMoteLifetimeS, 0.1). */
	float MotesPerSecond = 0.f;

	/** The plume beam's length out of the nozzle at the two plume levels, m; 0 hides the beam and its outer glow. */
	float PlumeLengthM = 0.f;

	/** The plume beam's brightness at the two plume levels; its outer glow shines at ExhaustPlumeGlowShare of it. */
	float PlumeIntensity = 0.f;
};

/**
 * The engine exhaust's rule (#74): turns the flight telemetry into ramped levels and one frame of layer values. Plain
 * C++ apart from reading the numbers; USKKBExhaustFxComponent steps it every tick and hands the frame to the nozzle,
 * its halo, the haze, the mote system and the plume.
 *
 * The exhaust follows the throttle; a lit afterburner or a running release boost lights the burner instead, so a boost
 * at throttle 0 shows the exhaust. Speed alone never lights it. Three pairs of levels chase the same thrust and burner
 * targets and all start moving on the same input change, each pair at its own rates, side by side. The motes and the
 * haze ramp fast, at ExhaustRiseS and ExhaustFallS, and are 0 at rest; motes already spawned live out their lifetime.
 * The plume rises at the same ExhaustRiseS but falls over its own, longer ExhaustPlumeFallS, so it is still fading
 * when the motes and the haze have stopped spawning; it is 0 at rest too. The nozzle's pair is slower, so it brightens
 * with a short rise, cools down slowly and keeps an idle glow at rest. Every layer's value is the same blend of its two
 * tuning numbers - one at full thrust, one at full burner - from its rest value.
 */
struct SEIKANKYUBIN_API FSKKBExhaustFx
{
	/** One step. Dt <= 0 returns the last frame unchanged. */
	FSKKBExhaustFrame Step(const FSKKBExhaustInput& In, const USKKBShipTuning& Numbers);

	/** Every level to 0: the motes, the haze and the plume dark, the nozzle at its idle glow. Returns that frame. */
	const FSKKBExhaustFrame& Reset(const USKKBShipTuning& Numbers);

	/** The last frame's levels with Numbers' values, for a tuning edit with no step to follow (a paused world). */
	const FSKKBExhaustFrame& Refresh(const USKKBShipTuning& Numbers);

	/** The last frame Step, Reset or Refresh made; all 0 until the first of them. */
	const FSKKBExhaustFrame& GetLast() const;

	/** The telemetry's fields as a step's input. */
	static FSKKBExhaustInput InputFromTelemetry(const FFlightTelemetry& T, float Dt);

	/** Lerp(Lerp(0, Full, ThrustLevel), Burner, BurnerLevel): a layer's value at the two levels. Off is always 0. */
	static float Blend(float Full, float Burner, float ThrustLevel, float BurnerLevel);

	/**
	 * The nozzle's brightness at its two levels: Idle + Blend(Full - Idle, Burner - Idle, ...), with Idle
	 * ExhaustNozzleIdleIntensity, Full GlowThrusterIntensity and Burner ExhaustNozzleBurnerIntensity.
	 */
	static float NozzleIntensityAt(const USKKBShipTuning& Numbers, float NozzleThrustLevel, float NozzleBurnerLevel);

private:
	/** Fills every layer value of Frame from its six levels and Numbers. */
	static void FillValues(FSKKBExhaustFrame& Frame, const USKKBShipTuning& Numbers);

	FSKKBExhaustFrame Last;
};
