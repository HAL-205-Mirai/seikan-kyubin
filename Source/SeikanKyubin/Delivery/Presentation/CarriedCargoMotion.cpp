#include "Delivery/Presentation/CarriedCargoMotion.h"

namespace
{
	const float CmPerMetre = 100.f;

	/** The share of the remaining gap a lag of LagS closes in DeltaSeconds; frame-rate independent. */
	float GetRollFollowAlpha(const float LagS, const float DeltaSeconds)
	{
		return LagS > 0.f ? 1.f - FMath::Exp(-DeltaSeconds / LagS) : 1.f;
	}

	float GetWave(const float ElapsedS, const float PeriodS)
	{
		return FMath::Sin(UE_TWO_PI * ElapsedS / PeriodS);
	}

}

float CarriedCargoMotion::GetFloatShare(const UCarriedCargoMotion& Motion, const float ShipSpeedCmS)
{
	const float FloatBelowCmS = Motion.FloatBelowSpeedMs * CmPerMetre;
	const float DragAboveCmS = FMath::Max(Motion.DragAboveSpeedMs * CmPerMetre, FloatBelowCmS + 1.f);
	return 1.f - FMath::SmoothStep(FloatBelowCmS, DragAboveCmS, ShipSpeedCmS);
}

FVector CarriedCargoMotion::GetPlaceOnShip(const UCarriedCargoMotion& Motion, const FVector& LookOffset, const float FloatShare)
{
	return LookOffset + Motion.DragOffset * (1.f - FloatShare);
}

float CarriedCargoMotion::GetBobCm(const UCarriedCargoMotion& Motion, const float FloatShare, const float ElapsedS)
{
	return FloatShare * Motion.BobHeightCm * GetWave(ElapsedS, Motion.BobPeriodS);
}

FVector2D CarriedCargoMotion::GetSwayDeg(const UCarriedCargoMotion& Motion, const float FloatShare, const float ElapsedS)
{
	const float RollDeg = FloatShare * Motion.SwayDeg * GetWave(ElapsedS, Motion.SwayPeriodS);
	// The pitch runs on the bob's period, a quarter turn ahead, so the nose dips as the cargo sinks.
	const float PitchDeg = FloatShare * Motion.SwayDeg * 0.5f * GetWave(ElapsedS + Motion.BobPeriodS * 0.25f, Motion.BobPeriodS);
	return FVector2D(PitchDeg, RollDeg);
}

FQuat CarriedCargoMotion::FollowRoll(const UCarriedCargoMotion& Motion, TOptional<float>& RollDeg, const FQuat& FlightDirection,
	const FQuat& ModelRotation, const float DeltaSeconds)
{
	// The tilt stays under 90 degrees in flight, so its Euler angles can be handled one by one without gimbal trouble.
	const FRotator Tilt = (FlightDirection.Inverse() * ModelRotation).Rotator();
	if (!RollDeg)
	{
		RollDeg = Tilt.Roll;
	}
	*RollDeg += FMath::FindDeltaAngleDegrees(*RollDeg, Tilt.Roll) * GetRollFollowAlpha(Motion.RollLagS, DeltaSeconds);
	return FlightDirection * FRotator(Tilt.Pitch, Tilt.Yaw, *RollDeg).Quaternion();
}
