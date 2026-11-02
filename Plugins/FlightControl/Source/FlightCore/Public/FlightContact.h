#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"

enum class EFlightImpactSeverity : uint8
{
	Normal,
	Warn,
	Danger
};

/** Debounces the LANDED state. */
struct FLIGHTCORE_API FFlightLandingDetector
{
	float HeldTime = 0.f;
	bool bLanded = false;

	/** Advances by Dt and returns the landed state. */
	bool Update(bool bContact, float SpeedMs, float AngularSpeedDeg, float Dt, const FFlightBodyParams& P);
};

/** Ground contact and impacts: what LANDED and LAST IMPACT are judged from. */
namespace FlightContact
{
	FLIGHTCORE_API bool IsInContact(double SecondsSinceLastHit, bool bHasGround, float AltitudeM, const FFlightBodyParams& P);

	/** Approach speed along the contact normal in m/s; the normal's sign convention does not matter. */
	FLIGHTCORE_API float ImpactSpeedMs(const FVector& VelocityBeforeCmS, const FVector& HitNormal, const FVector& ShipCenter, const FVector& ImpactPoint);

	FLIGHTCORE_API bool IsRecordableImpact(float SpeedMs, const FFlightBodyParams& P);

	FLIGHTCORE_API EFlightImpactSeverity ClassifyImpact(float SpeedMs, const FFlightBodyParams& P);
}
