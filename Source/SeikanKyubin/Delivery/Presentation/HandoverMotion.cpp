#include "Delivery/Presentation/HandoverMotion.h"

#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Kismet/KismetMathLibrary.h"
#include "Math/RotationMatrix.h"

namespace
{
	bool HasWindUp(const USpinHandoverMotion& Motion)
	{
		return Motion.bWindUp && Motion.WindUpDeg > 0.f && Motion.WindUpDurationS > 0.f;
	}

	float WindUpDeg(const USpinHandoverMotion& Motion)
	{
		return HasWindUp(Motion) ? Motion.WindUpDeg : 0.f;
	}

	float WindUpDurationS(const USpinHandoverMotion& Motion)
	{
		return HasWindUp(Motion) ? Motion.WindUpDurationS : 0.f;
	}
}

HandoverMotion::FSpinPlan HandoverMotion::PlanSpin(const FVector& Up, const FVector& TargetDirection, const FVector& FallbackAxis, const USpinHandoverMotion& Motion)
{
	const FVector UnitUp = Up.GetSafeNormal();
	const FVector UnitTarget = TargetDirection.GetSafeNormal();
	const FVector Cross = FVector::CrossProduct(UnitUp, UnitTarget);
	const double CrossLength = Cross.Size();
	const double AngleToTargetDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossLength, FVector::DotProduct(UnitUp, UnitTarget)));
	FSpinPlan Plan;
	Plan.Axis = CrossLength < MinSpinAxisLength ? FallbackAxis : Cross / CrossLength;
	Plan.TriggerAngleDeg = FMath::Max(static_cast<float>(AngleToTargetDeg) - Motion.ReleaseLeadDeg, -WindUpDeg(Motion));
	return Plan;
}

float HandoverMotion::SpinAngleDeg(const USpinHandoverMotion& Motion, float ElapsedRealS)
{
	const float WindUpS = WindUpDurationS(Motion);
	if (ElapsedRealS < WindUpS)
	{
		return UKismetMathLibrary::Ease(0.f, -WindUpDeg(Motion), ElapsedRealS / WindUpS, Motion.WindUpEaseFunc);
	}
	const float ForwardSwingS = ElapsedRealS - WindUpS;
	if (ForwardSwingS >= Motion.SpinDurationS)
	{
		return 360.f;
	}
	return UKismetMathLibrary::Ease(-WindUpDeg(Motion), 360.f, ForwardSwingS / Motion.SpinDurationS, Motion.SpinEaseFunc);
}

float HandoverMotion::SpinTimeAtAngleS(const USpinHandoverMotion& Motion, float AngleDeg)
{
	const float WindUpS = WindUpDurationS(Motion);
	if (AngleDeg <= -WindUpDeg(Motion))
	{
		return WindUpS;
	}
	if (AngleDeg >= 360.f)
	{
		return WindUpS + Motion.SpinDurationS;
	}
	// EEasingFunc has no closed inverse for every curve, so search the monotonic forward swing; 32 halvings exhaust float precision.
	constexpr int32 BisectionSteps = 32;
	float NotReachedS = WindUpS;
	float ReachedS = WindUpS + Motion.SpinDurationS;
	for (int32 Step = 0; Step < BisectionSteps; ++Step)
	{
		const float MiddleS = 0.5f * (NotReachedS + ReachedS);
		if (SpinAngleDeg(Motion, MiddleS) >= AngleDeg)
		{
			ReachedS = MiddleS;
		}
		else
		{
			NotReachedS = MiddleS;
		}
	}
	return ReachedS;
}

float HandoverMotion::CargoTravelStartS(const USpinHandoverMotion& Motion, const FSpinPlan& Plan)
{
	const float TriggerS = SpinTimeAtAngleS(Motion, Plan.TriggerAngleDeg);
	return Motion.CargoTravel == ECargoTravel::ToSurface ? TriggerS : FMath::Max(TriggerS - Motion.CargoTravelDurationS, 0.f);
}

float HandoverMotion::CargoTravelAlpha(const USpinHandoverMotion& Motion, float ElapsedRealS)
{
	if (ElapsedRealS >= Motion.CargoTravelDurationS)
	{
		return 1.f;
	}
	return UKismetMathLibrary::Ease(0.f, 1.f, ElapsedRealS / Motion.CargoTravelDurationS, Motion.CargoTravelEaseFunc);
}

float HandoverMotion::HullRimAfterAccent(float StrengthAtAccent, float FadeS, float SinceAccentS)
{
	if (SinceAccentS < 0.f || SinceAccentS >= FadeS)
	{
		return 0.f;
	}
	return StrengthAtAccent * (1.f - SinceAccentS / FadeS);
}

float HandoverMotion::SwingStartAngleDeg(const USpinHandoverMotion& Motion)
{
	return -WindUpDeg(Motion);
}

FVector HandoverMotion::FarSideFromSpinAxis(const FVector& SpinAxis, TConstArrayView<FVector> ModelPoints)
{
	const FVector Axis = SpinAxis.GetSafeNormal();
	FVector FarSide = FVector::ZeroVector;
	for (const FVector& Point : ModelPoints)
	{
		const FVector FromAxis = Point - Axis * FVector::DotProduct(Point, Axis);
		if (FromAxis.SizeSquared() > FarSide.SizeSquared())
		{
			FarSide = FromAxis;
		}
	}
	return FarSide;
}

FQuat HandoverMotion::RingRotation(const FVector& SpinAxis, const FVector& InPlaneReference, const FVector& DirectionToViewer, float MinFacing)
{
	const FVector Normal = SpinAxis.GetSafeNormal();
	const FVector Reference = (InPlaneReference - Normal * FVector::DotProduct(InPlaneReference, Normal)).GetSafeNormal();
	const FQuat Untilted = FRotationMatrix::MakeFromXZ(Reference, Normal).ToQuat();

	const double FacingCosine = FVector::DotProduct(Normal, DirectionToViewer);
	const double HaveRad = FMath::Acos(FMath::Min(1.0, FMath::Abs(FacingCosine)));
	const double WantRad = FMath::Acos(FMath::Clamp<double>(MinFacing, 0.0, 1.0));
	if (HaveRad <= WantRad)
	{
		return Untilted;
	}
	// Turning toward the viewer's side of the plane: the side the normal already leans to.
	const FVector TowardViewer = FacingCosine < 0.0 ? -DirectionToViewer : DirectionToViewer;
	const FVector TurnAxis = FVector::CrossProduct(Normal, TowardViewer).GetSafeNormal();
	return FQuat(TurnAxis, HaveRad - WantRad) * Untilted;
}
