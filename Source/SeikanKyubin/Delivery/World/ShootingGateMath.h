#pragma once

#include "CoreMinimal.h"

struct FRichCurve;

/** Which way a segment passes through a gate's disc; the value is the sign along the disc's axis. */
enum class EGateCrossing : int8
{
	AgainstAxis = -1,
	None = 0,
	AlongAxis = 1
};

namespace ShootingGateMath
{
	/** A flat round opening; Axis is the unit normal of the disc. */
	struct FDisc
	{
		FVector Centre = FVector::ZeroVector;
		FVector Axis = FVector::ForwardVector;
		double RadiusCm = 0.0;
	};

	/**
	 * Whether the segment From -> To passes through Disc, and which way. From must lie strictly on one side of the
	 * disc's plane and To on the plane or the other side, so a move that ends on the plane counts once and the next
	 * move, which starts there, does not count again. A segment parallel to the plane (zero-length included) never
	 * crosses. The rim belongs to the disc.
	 */
	SEIKANKYUBIN_API EGateCrossing Crossing(const FVector& From, const FVector& To, const FDisc& Disc);

	/** The snap round a gate: a sphere field of FieldRadiusCm round Centre that draws a ship onto the axis and through the disc. */
	struct FSnap
	{
		FVector Centre = FVector::ZeroVector;
		FVector Axis = FVector::ForwardVector;
		double OpeningRadiusCm = 0.0;
		double FieldRadiusCm = 0.0;
		double CenteringTimeS = 0.0;
		double CenteringLeadS = 0.0;
		double MaxPullSpeedMs = 0.0;
	};

	/** 0 at the field's edge and outside, rising linearly to 1 at OpeningRadiusCm from the centre; a field no larger than the opening is 1 inside it. */
	SEIKANKYUBIN_API double FieldDepth(const FVector& Location, const FSnap& Snap);

	/** The pull's strength, 0-1, read from Curve at the depth; a missing or empty curve reads the depth itself. */
	SEIKANKYUBIN_API double PullStrength(const FRichCurve* Curve, double Depth);

	/** False only while the ship moves away from the disc's plane faster than 1 m/s along the axis; both sides are entries. */
	SEIKANKYUBIN_API bool IsApproaching(const FVector& Location, const FVector& VelocityCmS, const FSnap& Snap);

	/**
	 * The gate's charge for a ship DistanceCm before the disc's plane that the snap took StartDistanceCm before it:
	 * (1 - DistanceCm / StartDistanceCm)^Exponent, clamped to 0-1; 1 on the plane, and 1 for a start on the plane.
	 */
	SEIKANKYUBIN_API double ApproachCharge(double DistanceCm, double StartDistanceCm, double Exponent);

	/** The axis direction a ship off the plane travels to reach it: +Axis before the plane, -Axis behind it. */
	SEIKANKYUBIN_API FVector TravelDirection(const FVector& Location, const FSnap& Snap);

	/**
	 * The pull's target velocity, m/s: toward the axis at the predicted lateral offset (offset plus lateral velocity times
	 * CenteringLeadS) over CenteringTimeS, capped at MaxPullSpeedMs, plus MaxPullSpeedMs along TravelDirection off the plane.
	 */
	SEIKANKYUBIN_API FVector PullTargetMs(const FVector& Location, const FVector& VelocityCmS, const FSnap& Snap);

	/**
	 * The stick push, X turn and Y pitch, that turns Nose toward Direction: each error over FullErrorDeg, clamped to
	 * [-1, 1], times Assist (clamped to [0, 0.95]). The turn's error is about world +Z, the pitch's is the elevation difference.
	 */
	SEIKANKYUBIN_API FVector2D AlignBias(const FVector& Nose, const FVector& Direction, double Assist, double FullErrorDeg);
}
