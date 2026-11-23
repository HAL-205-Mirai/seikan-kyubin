#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ViewFlowLibrary.generated.h"

UCLASS()
class VIEWFLOW_API UViewFlowLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Asks the world's view flow director to start a transition to View. False when there is no director or it ignores the request. */
	UFUNCTION(BlueprintCallable, Category="View Flow", meta=(WorldContext="WorldContextObject"))
	static bool GoToView(const UObject* WorldContextObject, FName View);
};
