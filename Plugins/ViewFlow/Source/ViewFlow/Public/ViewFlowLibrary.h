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

	/** Tells the world's director whether the menu parallax may follow the stick; the director keeps the last value. No director: nothing happens. */
	UFUNCTION(BlueprintCallable, Category="View Flow", meta=(WorldContext="WorldContextObject"))
	static void SetParallaxActive(const UObject* WorldContextObject, bool bActive);

	/** The director's smoothed menu parallax, each axis -1 to 1: X right, Y up the screen. Zero without a director. */
	UFUNCTION(BlueprintPure, Category="View Flow", meta=(WorldContext="WorldContextObject"))
	static FVector2D GetParallax(const UObject* WorldContextObject);
};
