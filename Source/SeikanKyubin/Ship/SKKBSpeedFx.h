#pragma once

#include "CoreMinimal.h"

class USKKBShipTuning;

/** What the speed effects read in one step. Locations are world, cm. */
struct FSKKBSpeedFxInput
{
	FVector TipLeftCm = FVector::ZeroVector;
	FVector TipRightCm = FVector::ZeroVector;
	/** The ship's velocity in the world, m/s: the speed lines' strength, direction and length. */
	FVector ShipVelocityMs = FVector::ZeroVector;
	double ShipSpeedMs = 0.0;
	/** The afterburner's top speed, m/s: the speed lines are all lit here. */
	double TopSpeedMs = 0.0;
	float Dt = 0.f;
	/** False while the ship is not locally controlled — what the component passes: no new trail, and the lines fade out. */
	bool bActive = true;
};

/** What the speed effects ask of their Niagara systems in one step. */
struct FSKKBSpeedFxFrame
{
	/**
	 * The ship's velocity in the world, m/s, capped at DustMaxFlowMs: it sets the lines' direction and length, not how
	 * fast the camera passes them (the lines stay in the world). The speed lines lie along it.
	 */
	FVector FlowMs = FVector::ZeroVector;
	/** How strong the speed lines are, 0-1: their share of DustMaxPerSecond. */
	float DustStrength = 0.f;
	/** The wing tips lay new trail. */
	bool bTrailEmit = false;
	/** How opaque a new trail point is, 0-1: its share of TrailAlpha. A point keeps the value it was born with. */
	float TrailStrength = 0.f;
	/** How long a new trail point lives, s. */
	float TrailLifetimeS = 0.f;
	/** A wing tip jumped this step (a reset, a warp): drop the trails, or they stretch across the jump. */
	bool bTrailJumped = false;
};

/**
 * The speed effects' rules, the prototype's speedDust.ts and trail.ts: when the wing tips lay trail and how strong the
 * speed lines are and which way they lie. Both come from the ship's own flight, never from the camera's motion, so a
 * camera that only looks around the ship lights no line, and in a drift the lines lie along the slide, not the nose.
 * Plain C++ apart from reading the numbers; USKKBSpeedFxComponent hands the result to Niagara.
 */
struct SEIKANKYUBIN_API FSKKBSpeedFx
{
	/** One step. Dt <= 0 returns the last frame with its jump request cleared: it has already been handed over. */
	FSKKBSpeedFxFrame Step(const FSKKBSpeedFxInput& In, const USKKBShipTuning& Numbers);

	/** The tangents of half the view's width (X) and height (Y), from a horizontal FOV in degrees. Aspect <= 0 counts as 1. */
	static FVector2D ViewExtents(float HorizontalFOVDeg, float Aspect);

private:
	FSKKBSpeedFxFrame Last;
	FVector PreviousTipLeftCm = FVector::ZeroVector;
	FVector PreviousTipRightCm = FVector::ZeroVector;
	/** The tips' history: kept across a change of possession, so a jump in that step is still reported. */
	bool bHasPreviousTips = false;
};
