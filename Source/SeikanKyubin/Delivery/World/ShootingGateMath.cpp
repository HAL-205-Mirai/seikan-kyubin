#include "Delivery/World/ShootingGateMath.h"

namespace ShootingGateMath
{
	EGateCrossing Crossing(const FVector& From, const FVector& To, const FDisc& Disc)
	{
		const double FromSide = FVector::DotProduct(From - Disc.Centre, Disc.Axis);
		const double ToSide = FVector::DotProduct(To - Disc.Centre, Disc.Axis);
		const bool bAlongAxis = FromSide < 0.0 && ToSide >= 0.0;
		const bool bAgainstAxis = FromSide > 0.0 && ToSide <= 0.0;
		if (!bAlongAxis && !bAgainstAxis)
		{
			return EGateCrossing::None;
		}
		const FVector PlanePoint = From + (To - From) * (FromSide / (FromSide - ToSide));
		if (FVector::DistSquared(PlanePoint, Disc.Centre) > FMath::Square(Disc.RadiusCm))
		{
			return EGateCrossing::None;
		}
		return bAlongAxis ? EGateCrossing::AlongAxis : EGateCrossing::AgainstAxis;
	}
}
