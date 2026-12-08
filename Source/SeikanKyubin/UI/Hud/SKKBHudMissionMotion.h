#pragma once

#include "CoreMinimal.h"
#include "SKKBHudMissionMotion.generated.h"

/** The MISSION bar's fade: ease out cubic in after the pickup, a linear fade out from the delivery (the prototype's `missionFrame`). */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudMissionFade
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0.0", Units = "s"))
	float FadeInS = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutS = 0.16f;

	/** Advances the fade by DeltaS and returns the bar's opacity; bShow false starts or continues the fade out. */
	float Advance(bool bShow, float DeltaS);

private:
	float ShownS = 0.f;
	float HiddenS = 0.f;
};
