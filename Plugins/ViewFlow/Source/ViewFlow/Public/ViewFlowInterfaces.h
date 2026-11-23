#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ViewFlowInterfaces.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UViewFlowControllable : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by the subject pawn: the flow takes it over in a view with Subject Pose Controlled and gives it back after. */
class VIEWFLOW_API IViewFlowControllable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="View Flow")
	void SetFlowControlled(bool bControlled);
};
