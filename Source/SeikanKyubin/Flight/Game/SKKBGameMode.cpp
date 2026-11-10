#include "Flight/Game/SKKBGameMode.h"

#include "Flight/Game/SKKBPlayerController.h"
#include "Ship/SKKBShipPawn.h"

ASKKBGameMode::ASKKBGameMode()
{
	DefaultPawnClass = ASKKBShipPawn::StaticClass();
	PlayerControllerClass = ASKKBPlayerController::StaticClass();
}
