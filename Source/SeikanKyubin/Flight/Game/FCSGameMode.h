#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FCSGameMode.generated.h"

/** Spawns the flight plugin's ship with the pause-menu player controller; the Blueprint child points them at BP_SeikanShip and BP_FCSPlayerController. */
UCLASS()
class SEIKANKYUBIN_API AFCSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFCSGameMode();
};
