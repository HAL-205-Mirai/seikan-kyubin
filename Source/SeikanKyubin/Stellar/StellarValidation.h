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

	UPROPERTY(VisibleAnywhere, Category="Validation") EStellarIssueSeverity Severity = EStellarIssueSeverity::Error;
	UPROPERTY(VisibleAnywhere, Category="Validation") FString Message;
};

USTRUCT()
struct SEIKANKYUBIN_API FStellarPotentialCollision
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Validation") FName PlanetA;
	UPROPERTY(VisibleAnywhere, Category="Validation") FName PlanetB;
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdA;
	UPROPERTY(VisibleAnywhere, Category="Validation") FName OrbitIdB;
	UPROPERTY(VisibleAnywhere, Category="Validation") float MinimumDistanceCm = 0.f;
	UPROPERTY(VisibleAnywhere, Category="Validation") float CollisionThresholdCm = 0.f;
};

struct FStellarBuildPlan
{
	TArray<int32> ValidStarIndices;
	TArray<int32> ValidOrbitIndices;
	TArray<int32> ValidPlanetIndices;
	TArray<FStellarValidationIssue> Issues;
};

namespace StellarValidation
{
	// Structural checks that decide which entries are built.
	SEIKANKYUBIN_API FStellarBuildPlan BuildPlan(const UStellarSystemDefinition& Definition);

	// BuildPlan issues plus checks that do not stop an entry from being built; loads classes and meshes.
	SEIKANKYUBIN_API TArray<FStellarValidationIssue> ValidateAll(const UStellarSystemDefinition& Definition);

	SEIKANKYUBIN_API TArray<FStellarPotentialCollision> FindPotentialCollisions(const UStellarSystemDefinition& Definition);
}
