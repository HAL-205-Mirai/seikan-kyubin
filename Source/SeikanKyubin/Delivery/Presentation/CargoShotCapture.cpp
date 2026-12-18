#include "Delivery/Presentation/CargoShotCapture.h"

namespace SKKBCargoShotCapture
{
	double RemainingRealS(double RemainingGameS, double TimeDilation)
	{
		if (RemainingGameS <= 0.0)
		{
			return 0.0;
		}
		return RemainingGameS / (TimeDilation > 0.0 ? TimeDilation : 1.0);
	}

	double ClosingAt(double RemainingS, double ClosingS)
	{
		if (ClosingS <= 0.0)
		{
			return 1.0;
		}
		return FMath::Clamp(1.0 - RemainingS / ClosingS, 0.0, 1.0);
	}

	double RingAngleAt(double CurrentDeg, double Progress, double DeltaRealS)
	{
		const double RateDegS = FMath::Lerp(RingIdleDegS, RingFullDegS, FMath::Clamp(Progress, 0.0, 1.0));
		return CurrentDeg + RateDegS * DeltaRealS;
	}

	double FadeInAt(double AgeS, double FadeInS)
	{
		if (FadeInS <= 0.0)
		{
			return 1.0;
		}
		return FMath::Clamp(AgeS / FadeInS, 0.0, 1.0);
	}
}
