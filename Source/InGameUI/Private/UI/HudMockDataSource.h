// TODO(remove): PIE visual mock until the game data source exists.
#pragma once

#include "CoreMinimal.h"
#include "UI/HudDataSource.h"
#include "HudMockDataSource.generated.h"

/** Moving fake flight values and an 8 s combo loop, so the HUD can be judged in PIE before the game feeds it. */
UCLASS()
class UHudMockDataSource : public UHudDataSource
{
	GENERATED_BODY()

public:
	virtual void Gather(FHudFrameInput& Out, float DeltaTime) override;

private:
	float Time = 0.f;
	float LastCycleTime = 0.f;
	float Score = 12000.f;
	int32 Pool = 0;
	float LastEventTime = 0.f;
};
