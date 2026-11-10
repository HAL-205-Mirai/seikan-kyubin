#pragma once

#include "CoreMinimal.h"
#include "UI/HudDataSource.h"
#include "FlightHudDataSource.generated.h"

/** Feeds the HUD from its owning ASKKBPlayerController. Named by DataSourceClass in [/Script/InGameUI.PlayerUISubsystem]. */
UCLASS()
class SEIKANKYUBIN_API UFlightHudDataSource : public UHudDataSource
{
	GENERATED_BODY()

public:
	virtual void Gather(FHudFrameInput& Out, float DeltaTime) override;

private:
	/** One warning per source; otherwise every frame it cannot reach its controller would log. */
	bool bWarnedNoController = false;
};
