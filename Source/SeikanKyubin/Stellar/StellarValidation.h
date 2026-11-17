#pragma once

#include "CoreMinimal.h"
#include "StellarValidation.generated.h"

class UStellarSystemDefinition;

UENUM()
enum class EStellarIssueSeverity : uint8
{
	Warning,
	Error
};

USTRUCT()
struct SEIKANKYUBIN_API FStellarValidationIssue
{
	GENERATED_BODY()

	/** Error: the entry is not built, or the asset fails validation. Warning: the entry is still built. */
	UPROPERTY(VisibleAnywhere, Category="Validation") EStellarIssueSeverity Severity = EStellarIssueSeverity::Error;
	/** [Kind Id] followed by the problem. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FString Message;
};

USTRUCT()
struct SEIKANKYUBIN_API FStellarPotentialCollision
{
	GENERATED_BODY()

	/** First body of the pair: a star or a planet ID. Stars come before planets. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName BodyA;
	/** Second body of the pair: a star or a planet ID. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName BodyB;
	/** Orbit of BodyA; None for a star, which moves on its own path round the system's Z axis. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdA;
	/** Orbit of BodyB; None for a star. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdB;
	/** Closest the two bodies can come, in cm: between two paths, or from their speeds and phases on one path. */
	UPROPERTY(VisibleAnywhere, Category="Validation") float MinimumDistanceCm = 0.f;
	/** Sum of both collision radii plus SafetyMarginCm, in cm; reported when MinimumDistanceCm is not larger. */
	UPROPERTY(VisibleAnywhere, Category="Validation") float CollisionThresholdCm = 0.f;
};

struct FStellarBuildPlan
{
	TArray<int32> ValidStarIndices;
	TArray<int32> ValidOrbitIndices;
	TArray<int32> ValidPlanetIndices;
	TArray<FStellarValidationIssue> Issues;
};

struct FStellarValidationResult
{
	TArray<FStellarValidationIssue> Issues;
	TArray<FStellarPotentialCollision> PotentialCollisions;
};

namespace StellarValidation
{
	// Structural checks that decide which entries are built.
	SEIKANKYUBIN_API FStellarBuildPlan BuildPlan(const UStellarSystemDefinition& Definition);

	// BuildPlan issues, checks that do not stop an entry from being built, and potential collisions; loads classes and meshes.
	SEIKANKYUBIN_API FStellarValidationResult Validate(const UStellarSystemDefinition& Definition);
}
