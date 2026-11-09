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

struct FStellarBuildPlan
{
	TArray<int32> ValidStarIndices;
	TArray<int32> ValidOrbitIndices;
	TArray<int32> ValidPlanetIndices;
	TArray<FStellarValidationIssue> Issues;
};

namespace StellarValidation
{
	SEIKANKYUBIN_API FStellarBuildPlan BuildPlan(const UStellarSystemDefinition& Definition);
}
