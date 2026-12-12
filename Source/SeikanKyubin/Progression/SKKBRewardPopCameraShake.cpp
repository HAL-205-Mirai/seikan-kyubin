#include "Progression/SKKBRewardPopCameraShake.h"

#include "Shakes/PerlinNoiseCameraShakePattern.h"

USKKBRewardPopCameraShake::USKKBRewardPopCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	UPerlinNoiseCameraShakePattern* Pattern = CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("Pattern"));
	Pattern->Duration = 10.f / 60.f;
	Pattern->BlendInTime = 0.f;
	Pattern->BlendOutTime = Pattern->Duration;
	Pattern->LocationAmplitudeMultiplier = 0.f;
	Pattern->FOV.Amplitude = 0.f;
	Pattern->Roll.Amplitude = 0.f;
	Pattern->Pitch.Amplitude = 0.6f;
	Pattern->Pitch.Frequency = 20.f;
	Pattern->Yaw.Amplitude = 0.6f;
	Pattern->Yaw.Frequency = 15.f;
	SetRootShakePattern(Pattern);
}
