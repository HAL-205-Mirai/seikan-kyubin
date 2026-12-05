#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UI/HudTypes.h"
#include "HudAnimationConfig.generated.h"

/** The HUD's animation timing; the HUD root references one, and edits show at once in the designer and in PIE. */
UCLASS(BlueprintType)
class FLIGHTHUD_API UHudAnimationConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudComboTuning Combo;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudBannerTuning Banner;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudSpeedRequirementTuning SpeedRequirement;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudRoundIntroTuning RoundIntro;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudRoundEndTuning RoundEnd;
};
