#include "FlightDriftState.h"

#include "FlightCoreLimits.h"

void FFlightDriftState::Reset()
{
	*this = FFlightDriftState();
}

namespace FlightDriftCharge
{
	int32 Level(float ChargeSeconds, float SecondsPerLevel)
	{
		const float PerLevel = FMath::Max(SecondsPerLevel, FlightCoreLimits::MinDriftSecondsPerLevel);
		// The epsilon lets 60 steps of 1/60 s reach level 1 despite float accumulation.
		const int32 Whole = FMath::FloorToInt(ChargeSeconds / PerLevel + 1e-4f);
		return FMath::Clamp(Whole, 0, FlightCoreLimits::DriftChargeLevels);
	}

	float Fraction(float ChargeSeconds, float SecondsPerLevel)
	{
		const float PerLevel = FMath::Max(SecondsPerLevel, FlightCoreLimits::MinDriftSecondsPerLevel);
		return FMath::Clamp(ChargeSeconds / (FlightCoreLimits::DriftChargeLevels * PerLevel), 0.f, 1.f);
	}
}
