#include "Ship/Exhaust/SKKBExhaustBend.h"

#include "Ship/SKKBShipTuning.h"

const FVector2f& FSKKBExhaustBend::Advance(const FVector2f& SwingRateDegS, const float DeltaSeconds,
	const USKKBShipTuning& Tuning)
{
	if (DeltaSeconds <= 0.f || !FMath::IsFinite(DeltaSeconds)
		|| !FMath::IsFinite(SwingRateDegS.X) || !FMath::IsFinite(SwingRateDegS.Y))
	{
		return BendDeg;
	}

	const double MaxDeg = FMath::Clamp(static_cast<double>(Tuning.ExhaustTurnBendMaxDeg), 0.0, 45.0);
	const double FullRateDegS = Tuning.ExhaustTurnBendFullRateDegS;
	FVector2D Target = FVector2D::ZeroVector;
	if (MaxDeg > 0.0 && FullRateDegS > 0.0)
	{
		const FVector2D Rate(SwingRateDegS);
		Target = Rate * (MaxDeg / FMath::Max(FullRateDegS, Rate.Size()));
	}

	const double LagS = Tuning.ExhaustTurnBendLagS;
	const FVector2D Current(BendDeg);
	const double Alpha = LagS > 0.0 ? 1.0 - FMath::Exp(-static_cast<double>(DeltaSeconds) / LagS) : 1.0;
	BendDeg = FVector2f(Current + (Target - Current) * Alpha);
	return BendDeg;
}

void FSKKBExhaustBend::Reset()
{
	BendDeg = FVector2f::ZeroVector;
}
