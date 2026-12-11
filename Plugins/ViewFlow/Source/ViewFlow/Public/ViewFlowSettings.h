#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ViewFlowSettings.generated.h"

class UViewFlowStageWidget;

/** Project Settings > Plugins > View Flow. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="View Flow"))
class VIEWFLOW_API UViewFlowSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UViewFlowSettings()
	{
		CategoryName = TEXT("Plugins");
	}

	/** The widget every flow panel is added to. */
	UPROPERTY(Config, EditAnywhere, Category="Stage")
	TSoftClassPtr<UViewFlowStageWidget> StageClass = TSoftClassPtr<UViewFlowStageWidget>(FSoftObjectPath(TEXT("/ViewFlow/WBP_ViewFlowStage.WBP_ViewFlowStage_C")));

	/** The resolution the panels are designed for; the stage scales it to fit the screen. */
	UPROPERTY(Config, EditAnywhere, Category="Stage")
	FIntPoint DesignSize = FIntPoint(1920, 1080);

	/** Z order of the stage in the player's screen: above the HUD root at 5, below the pause menu at 100. */
	UPROPERTY(Config, EditAnywhere, Category="Stage")
	int32 ViewportZOrder = 10;
};
