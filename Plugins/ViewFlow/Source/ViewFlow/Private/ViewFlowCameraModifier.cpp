#include "ViewFlowCameraModifier.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "ViewFlowDirector.h"

UViewFlowCameraModifier::UViewFlowCameraModifier()
{
	// The last modifier to run, so the flow's camera replaces the others' results.
	Priority = 255;
}

bool UViewFlowCameraModifier::ModifyCamera(const float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	const APlayerController* Controller = CameraOwner ? CameraOwner->GetOwningPlayerController() : nullptr;
	AViewFlowDirector* FlowDirector = Director.Get();
	if (!Controller || !FlowDirector)
	{
		return false;
	}

	int32 ViewWidth = 0;
	int32 ViewHeight = 0;
	Controller->GetViewportSize(ViewWidth, ViewHeight);
	if (ViewWidth > 0 && ViewHeight > 0)
	{
		FlowDirector->EvaluateCamera(InOutPOV, FVector2D(ViewWidth, ViewHeight));
	}
	return false;
}
