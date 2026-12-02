#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ViewFlowActions.generated.h"

class APawn;
class AViewFlowDirector;

/** What an action runs with: the director that fires it and the subject pawn at that moment, if any. */
USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowActionContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="View Flow")
	TObjectPtr<AViewFlowDirector> Director;

	UPROPERTY(BlueprintReadOnly, Category="View Flow")
	TObjectPtr<APawn> Subject;
};

/** One thing a transition event does. Subclass it in C++ or Blueprint and add it to a transition's Events. */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class VIEWFLOW_API UViewFlowAction : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, Category="View Flow")
	void Execute(const FViewFlowActionContext& Context);
	virtual void Execute_Implementation(const FViewFlowActionContext& Context) {}
};
