#include "FlightContact.h"

#include "FlightCoreMath.h"

bool FFlightLandingDetector::Update(bool bContact, float SpeedMs, float AngularSpeedDeg, float Dt, const FFlightBodyParams& P)
{
	const bool bStill = bContact && SpeedMs < P.LandedMaxSpeed && AngularSpeedDeg < P.LandedMaxAngularSpeed;
	if (!bStill)
	{
		HeldTime = 0.f;
		bLanded = false;
		return false;
	}
	HeldTime += Dt;
	bLanded = HeldTime >= P.LandedHoldTime;
	return bLanded;
}

namespace FlightContact
{
	bool IsInContact(double SecondsSinceLastHit, bool bHasGround, float AltitudeM, const FFlightBodyParams& P)
	{
		return SecondsSinceLastHit <= P.ContactWindow || (bHasGround && AltitudeM <= P.ContactAltitude);
	}

	float ImpactSpeedMs(const FVector& VelocityBeforeCmS, const FVector& HitNormal, const FVector& ShipCenter, const FVector& ImpactPoint)
	{
		FVector Normal = HitNormal.GetSafeNormal();
		if (Normal.IsZero())
		{
			return 0.f;
		}
		// Orient the normal from the contact toward the ship; approaching means moving against it.
		if (FVector::DotProduct(Normal, ShipCenter - ImpactPoint) < 0.0)
		{
			Normal = -Normal;
		}
		return static_cast<float>(FMath::Max(0.0, -FVector::DotProduct(VelocityBeforeCmS, Normal) / FlightCoreMath::CmPerMeter));
	}

	bool IsRecordableImpact(float SpeedMs, const FFlightBodyParams& P)
	{
		return SpeedMs >= P.MinImpactSpeed;
	}

	EFlightImpactSeverity ClassifyImpact(float SpeedMs, const FFlightBodyParams& P)
	{
		if (SpeedMs >= P.ImpactDangerSpeed)
		{
			return EFlightImpactSeverity::Danger;
		}
		return SpeedMs >= P.ImpactWarnSpeed ? EFlightImpactSeverity::Warn : EFlightImpactSeverity::Normal;
	}
}
