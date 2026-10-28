#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FCSGameMode.generated.h"

/** Spawns the ship with the pause-menu player controller; the Blueprint child points them at BP_Ship and BP_FCSPlayerController. */
UCLASS()
class FCS_OUTERWILDS_API AFCSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFCSGameMode();
};
