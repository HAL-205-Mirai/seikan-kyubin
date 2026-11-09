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

	/** First planet of the pair. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName PlanetA;
	/** Second planet of the pair. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName PlanetB;
	/** Orbit of PlanetA. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdA;
	/** Orbit of PlanetB. */
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdB;
	/** Closest the two planets can come, in cm: between two orbit paths, or on a shared orbit from their speeds and phases. */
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
