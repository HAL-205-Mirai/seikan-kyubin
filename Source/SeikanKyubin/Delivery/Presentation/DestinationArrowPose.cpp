#include "Delivery/Presentation/DestinationArrowPose.h"

namespace DestinationArrowPose
{
	FQuat ArrowRotation(const FVector& DirectionInCameraSpace)
	{
		return FRotationMatrix::MakeFromX(DirectionInCameraSpace).ToQuat();
	}

	FQuat TiltedArrowRotation(const FVector& DirectionInCameraSpace, float ViewElevationDeg)
	{
		return ArrowRotation(FRotator(-ViewElevationDeg, 0.f, 0.f).RotateVector(DirectionInCameraSpace));
	}
}
