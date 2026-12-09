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

	/** The bar starts this far from its place when it shows (negative is above). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	float SlideInFromY = -40.f;

	/** The bar ends this far from its place when it is dismissed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	float SlideOutToY = 40.f;

	/** Advances the fade by DeltaS and returns the bar's opacity; bShow false starts or continues the fade out. */
	float Advance(bool bShow, float DeltaS);

	/** The bar's vertical offset from its place, as of the last Advance. */
	float SlideY() const;

private:
	float FadeInProgress = 0.f;
	float FadeOutFactor = 1.f;
	float ShownS = 0.f;
	float HiddenS = 0.f;
};
