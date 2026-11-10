#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SKKBGameMode.generated.h"

/** Spawns the flight plugin's ship with the pause-menu player controller; the Blueprint child points them at BP_SeikanShip and BP_SKKBPlayerController. */
UCLASS()
class SEIKANKYUBIN_API ASKKBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASKKBGameMode();
};
