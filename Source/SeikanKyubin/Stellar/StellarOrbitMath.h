#pragma once

#include "CoreMinimal.h"

struct FOrbitDefinition;

namespace StellarOrbitMath
{
	SEIKANKYUBIN_API FVector CenteredMeshOffset(const FVector& BoundsOrigin, float Scale);
	SEIKANKYUBIN_API float SemiMinorAxisOf(const FOrbitDefinition& Orbit);
	SEIKANKYUBIN_API FTransform OrbitLocalTransform(const FOrbitDefinition& Orbit);
	SEIKANKYUBIN_API FVector LocalPointAtPhase(double SemiMajorAxis, double SemiMinorAxis, double PhaseDeg);
	SEIKANKYUBIN_API double PhaseAt(double InitialPhaseDeg, double SpeedDegS, double ElapsedS);
	SEIKANKYUBIN_API FQuat SpinAt(const FVector& SpinAxis, double SpinSpeedDegS, double ElapsedS);
	SEIKANKYUBIN_API TOptional<double> PeriodSeconds(double SpeedDegS, double TimeScale);
	SEIKANKYUBIN_API FString FormatPeriod(TOptional<double> Seconds);
}
