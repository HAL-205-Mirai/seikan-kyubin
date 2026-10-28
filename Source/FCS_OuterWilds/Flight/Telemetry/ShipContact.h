#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipFlightParams.h"

enum class EImpactSeverity : uint8
{
	Normal,
	Warn,
	Danger
};

/** Debounces the LANDED state. */
struct FCS_OUTERWILDS_API FLandingDetector
{
	float HeldTime = 0.f;
	bool bLanded = false;

	/** Advances by Dt and returns the landed state. */
	bool Update(bool bContact, float SpeedMs, float AngularSpeedDeg, float Dt, const FShipFlightParams& P);
};

/** Ground contact and impacts: what LANDED and LAST IMPACT are judged from. */
namespace ShipContact
{
	FCS_OUTERWILDS_API bool IsInContact(double SecondsSinceLastHit, bool bHasGround, float AltitudeM, const FShipFlightParams& P);

	/** Approach speed along the contact normal in m/s; the normal's sign convention does not matter. */
	FCS_OUTERWILDS_API float ImpactSpeedMs(const FVector& VelocityBeforeCmS, const FVector& HitNormal, const FVector& ShipCenter, const FVector& ImpactPoint);

	FCS_OUTERWILDS_API bool IsRecordableImpact(float SpeedMs, const FShipFlightParams& P);

	FCS_OUTERWILDS_API EImpactSeverity ClassifyImpact(float SpeedMs, const FShipFlightParams& P);
}
