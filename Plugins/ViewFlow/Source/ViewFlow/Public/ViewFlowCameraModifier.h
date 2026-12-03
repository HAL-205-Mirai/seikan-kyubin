#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "ViewFlowCameraModifier.generated.h"

class AViewFlowDirector;

/** Hands the final camera of the player to the director, which writes the flow's camera into it. */
UCLASS()
class VIEWFLOW_API UViewFlowCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	UViewFlowCameraModifier();

	TWeakObjectPtr<AViewFlowDirector> Director;

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
};
