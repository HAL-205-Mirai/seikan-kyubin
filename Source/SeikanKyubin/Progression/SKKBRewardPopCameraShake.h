#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "SKKBRewardPopCameraShake.generated.h"

/** The reward pop's light shake: rotation only, strong at once and settling within 10 frames. */
UCLASS()
class SEIKANKYUBIN_API USKKBRewardPopCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	USKKBRewardPopCameraShake(const FObjectInitializer& ObjectInitializer);
};
