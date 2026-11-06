#pragma once

#include "CoreMinimal.h"

class USeikanShipTuning;

/** What the speed effects read in one step. Locations are world, cm. */
struct FSeikanSpeedFxInput
{
	FVector CameraCm = FVector::ZeroVector;
	FVector TipLeftCm = FVector::ZeroVector;
	FVector TipRightCm = FVector::ZeroVector;
	double ShipSpeedMs = 0.0;
	/** The afterburner's top speed, m/s: the speed lines are all lit here. */
	double TopSpeedMs = 0.0;
	float Dt = 0.f;
	/** False while the ship is not locally controlled — what the component passes: no new trail, and the lines fade out. */
	bool bActive = true;
};

/** What the speed effects ask of their Niagara systems in one step. */
struct FSeikanSpeedFxFrame
{
	/**
	 * The camera's motion in the world, m/s, capped at DustMaxFlowMs: it sets the lines' direction and length, not how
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
 * speed lines are and which way they lie. The flow is the camera's own motion, not the ship's, so the lines lie sideways
 * in a drift and the camera's lag shows in them. Plain C++ apart from reading the numbers; USeikanSpeedFxComponent hands
 * the result to Niagara.
 */
struct SEIKANKYUBIN_API FSeikanSpeedFx
{
	/** One step. Dt <= 0 returns the last frame with its jump request cleared: it has already been handed over. */
	FSeikanSpeedFxFrame Step(const FSeikanSpeedFxInput& In, const USeikanShipTuning& Numbers);

	/** The tangents of half the view's width (X) and height (Y), from a horizontal FOV in degrees. Aspect <= 0 counts as 1. */
	static FVector2D ViewExtents(float HorizontalFOVDeg, float Aspect);

private:
	FSeikanSpeedFxFrame Last;
	FVector PreviousCameraCm = FVector::ZeroVector;
	FVector PreviousTipLeftCm = FVector::ZeroVector;
	FVector PreviousTipRightCm = FVector::ZeroVector;
	/** The camera's history: false makes the next step's camera motion flow, whatever the tips did. */
	bool bHasPreviousCamera = false;
	/** The tips' history: kept across a change of possession, so a jump in that step is still reported. */
	bool bHasPreviousTips = false;
	bool bWasActive = false;
};
