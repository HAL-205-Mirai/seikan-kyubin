#include "Delivery/World/ShootingGateMath.h"

#include "Curves/RichCurve.h"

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

	double FieldDepth(const FVector& Location, const FSnap& Snap)
	{
		const double FieldRadiusCm = FMath::Max(Snap.FieldRadiusCm, 0.0);
		const double OpeningRadiusCm = FMath::Max(Snap.OpeningRadiusCm, 0.0);
		const double DistanceCm = FVector::Dist(Location, Snap.Centre);
		if (FieldRadiusCm <= OpeningRadiusCm)
		{
			return DistanceCm < FieldRadiusCm ? 1.0 : 0.0;
		}
		return FMath::Clamp((FieldRadiusCm - DistanceCm) / (FieldRadiusCm - OpeningRadiusCm), 0.0, 1.0);
	}

	double PullStrength(const FRichCurve* Curve, double Depth)
	{
		const double ClampedDepth = FMath::Clamp(Depth, 0.0, 1.0);
		if (!Curve || Curve->GetNumKeys() == 0)
		{
			return ClampedDepth;
		}
		return FMath::Clamp(static_cast<double>(Curve->Eval(static_cast<float>(ClampedDepth))), 0.0, 1.0);
	}

	bool IsApproaching(const FVector& Location, const FVector& VelocityCmS, const FSnap& Snap)
	{
		const double AlongCm = FVector::DotProduct(Location - Snap.Centre, Snap.Axis);
		const double AxialCmS = FVector::DotProduct(VelocityCmS, Snap.Axis);
		if (AlongCm < 0.0)
		{
			return AxialCmS >= -100.0;
		}
		if (AlongCm > 0.0)
		{
			return AxialCmS <= 100.0;
		}
		return true;
	}

	double ApproachCharge(double DistanceCm, double StartDistanceCm, double Exponent)
	{
		if (StartDistanceCm <= 0.0)
		{
			return 1.0;
		}
		return FMath::Pow(FMath::Clamp(1.0 - DistanceCm / StartDistanceCm, 0.0, 1.0), Exponent);
	}

	FVector TravelDirection(const FVector& Location, const FSnap& Snap)
	{
		return FVector::DotProduct(Location - Snap.Centre, Snap.Axis) > 0.0 ? -Snap.Axis : Snap.Axis;
	}

	FVector PullTargetMs(const FVector& Location, const FVector& VelocityCmS, const FSnap& Snap)
	{
		const double CapMs = FMath::Max(Snap.MaxPullSpeedMs, 0.0);
		const double CenteringS = FMath::Max(Snap.CenteringTimeS, 0.01);
		const double LeadS = FMath::Max(Snap.CenteringLeadS, 0.0);

		const FVector OffsetM = (Location - Snap.Centre) * 0.01;
		const double AlongM = FVector::DotProduct(OffsetM, Snap.Axis);
		const FVector LateralOffsetM = OffsetM - Snap.Axis * AlongM;
		const FVector VelocityMs = VelocityCmS * 0.01;
		const FVector LateralVelocityMs = VelocityMs - Snap.Axis * FVector::DotProduct(VelocityMs, Snap.Axis);

		const FVector LateralTargetMs =
			(-(LateralOffsetM + LateralVelocityMs * LeadS) / CenteringS).GetClampedToMaxSize(CapMs);
		if (AlongM == 0.0)
		{
			return LateralTargetMs;
		}
		return LateralTargetMs + TravelDirection(Location, Snap) * CapMs;
	}

	FVector2D AlignBias(const FVector& Nose, const FVector& Direction, double Assist, double FullErrorDeg)
	{
		const double ClampedAssist = FMath::Clamp(Assist, 0.0, 0.95);
		const double ClampedFullErrorDeg = FMath::Max(FullErrorDeg, 0.1);

		// A horizontal part under 1 mm has no heading (a nose straight up), so the turn error stays zero.
		double TurnErrorDeg = 0.0;
		if (FVector2D(Nose).Size() >= 1.0e-3 && FVector2D(Direction).Size() >= 1.0e-3)
		{
			const double CrossZ = Nose.X * Direction.Y - Nose.Y * Direction.X;
			const double Dot = Nose.X * Direction.X + Nose.Y * Direction.Y;
			TurnErrorDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
			// An exactly opposite direction has no side; atan2 may read it as -180, so it counts as +180.
			if (TurnErrorDeg <= -180.0)
			{
				TurnErrorDeg = 180.0;
			}
		}
		const double PitchErrorDeg = FMath::RadiansToDegrees(
			FMath::Asin(FMath::Clamp(Direction.Z, -1.0, 1.0)) - FMath::Asin(FMath::Clamp(Nose.Z, -1.0, 1.0)));

		return FVector2D(
			FMath::Clamp(TurnErrorDeg / ClampedFullErrorDeg, -1.0, 1.0) * ClampedAssist,
			FMath::Clamp(PitchErrorDeg / ClampedFullErrorDeg, -1.0, 1.0) * ClampedAssist);
	}
}
