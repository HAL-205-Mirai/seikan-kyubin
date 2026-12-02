#pragma once

#include "CoreMinimal.h"

/** The arrow stage's frame is the player camera's frame: X forward, Y right, Z up. */
namespace DestinationArrowPose
{
	/** The arrow's rotation whose X axis points along DirectionInCameraSpace. */
	SEIKANKYUBIN_API FQuat ArrowRotation(const FVector& DirectionInCameraSpace);

	/** The point DepthCm ahead of the camera on the view ray of a screen pixel; the ray must point ahead (X > 0). */
	SEIKANKYUBIN_API FVector PointAtDepth(const FVector& RayDirectionInCameraSpace, float DepthCm);

	/** ArrowRotation of the direction as seen from a view raised by ViewElevationDeg: a forward arrow pitches down by that angle, and no arrow rolls. */
	SEIKANKYUBIN_API FQuat TiltedArrowRotation(const FVector& DirectionInCameraSpace, float ViewElevationDeg);
}
