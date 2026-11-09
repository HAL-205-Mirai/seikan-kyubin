#pragma once

#include "CoreMinimal.h"

struct FOrbitDefinition;

namespace StellarOrbitMath
{
	SEIKANKYUBIN_API FVector CenteredMeshOffset(const FVector& BoundsOrigin, float Scale);
	SEIKANKYUBIN_API float SemiMinorAxisOf(const FOrbitDefinition& Orbit);
	SEIKANKYUBIN_API FTransform OrbitLocalTransform(const FOrbitDefinition& Orbit);
	SEIKANKYUBIN_API FVector LocalPointAtPhase(double SemiMajorAxis, double SemiMinorAxis, double PhaseDeg);
}
