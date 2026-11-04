#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/HudTypes.h"
#include "HudDataSource.generated.h"

/** What the HUD reads each frame. The game side subclasses it and hands an instance to UFlightHUDWidget::SetDataSource. */
UCLASS(Abstract)
class FLIGHTHUD_API UHudDataSource : public UObject
{
	GENERATED_BODY()

public:
	/** Fills this frame's input. Not called while the game is paused. */
	virtual void Gather(FHudFrameInput& Out, float DeltaTime) PURE_VIRTUAL(UHudDataSource::Gather, );
};
