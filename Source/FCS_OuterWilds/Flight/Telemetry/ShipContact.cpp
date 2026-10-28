#include "Flight/Telemetry/ShipContact.h"

#include "Flight/Control/FlightMath.h"

bool FLandingDetector::Update(bool bContact, float SpeedMs, float AngularSpeedDeg, float Dt, const FShipFlightParams& P)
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

namespace ShipContact
{
	bool IsInContact(double SecondsSinceLastHit, bool bHasGround, float AltitudeM, const FShipFlightParams& P)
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
		return static_cast<float>(FMath::Max(0.0, -FVector::DotProduct(VelocityBeforeCmS, Normal) / FlightMath::CmPerMeter));
	}

	bool IsRecordableImpact(float SpeedMs, const FShipFlightParams& P)
	{
		return SpeedMs >= P.MinImpactSpeed;
	}

	EImpactSeverity ClassifyImpact(float SpeedMs, const FShipFlightParams& P)
	{
		if (SpeedMs >= P.ImpactDangerSpeed)
		{
			return EImpactSeverity::Danger;
		}
		return SpeedMs >= P.ImpactWarnSpeed ? EImpactSeverity::Warn : EImpactSeverity::Normal;
	}
}
