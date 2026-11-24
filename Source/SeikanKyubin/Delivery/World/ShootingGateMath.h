#pragma once

#include "CoreMinimal.h"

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
}
