#pragma once

#include "CoreMinimal.h"

struct SEIKANKYUBIN_API FOrbitCurve
{
	FTransform OrbitWorld = FTransform::Identity;
	double SemiMajorAxis = 0.0;
	double SemiMinorAxis = 0.0;

	FVector PointAt(double PhaseDeg) const;
};

struct FOrbitDistanceResult
{
	double MinDistanceCm = 0.0;
	double PhaseADeg = 0.0;
	double PhaseBDeg = 0.0;
};

namespace StellarOrbitDistance
{
	// Geometric distance between the two paths; phase and time are ignored.
	SEIKANKYUBIN_API FOrbitDistanceResult MinimumDistance(const FOrbitCurve& A, const FOrbitCurve& B);

	// Closest two points on one path come while they move together, PhaseGapDeg apart.
	SEIKANKYUBIN_API double MinimumDistanceAtPhaseGap(const FOrbitCurve& Curve, double PhaseGapDeg);
}
