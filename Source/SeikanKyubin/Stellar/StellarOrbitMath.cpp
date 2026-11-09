#include "Stellar/StellarOrbitMath.h"

#include "Stellar/StellarSystemDefinition.h"

FVector StellarOrbitMath::CenteredMeshOffset(const FVector& BoundsOrigin, float Scale)
{
	return -BoundsOrigin * Scale;
}

float StellarOrbitMath::SemiMinorAxisOf(const FOrbitDefinition& Orbit)
{
	return Orbit.Shape == EStellarOrbitShape::Circle ? Orbit.SemiMajorAxis : Orbit.SemiMinorAxis;
}

FTransform StellarOrbitMath::OrbitLocalTransform(const FOrbitDefinition& Orbit)
{
	return FTransform(Orbit.PlaneOrientation, Orbit.CenterOffset);
}

FVector StellarOrbitMath::LocalPointAtPhase(double SemiMajorAxis, double SemiMinorAxis, double PhaseDeg)
{
	const double PhaseRad = FMath::DegreesToRadians(PhaseDeg);
	return FVector(SemiMajorAxis * FMath::Cos(PhaseRad), SemiMinorAxis * FMath::Sin(PhaseRad), 0.0);
}
