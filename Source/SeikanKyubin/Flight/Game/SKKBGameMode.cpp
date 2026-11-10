#include "Flight/Game/SKKBGameMode.h"

#include "Flight/Game/SKKBPlayerController.h"
#include "Ship/SeikanShipPawn.h"

ASKKBGameMode::ASKKBGameMode()
{
	DefaultPawnClass = ASeikanShipPawn::StaticClass();
	PlayerControllerClass = ASKKBPlayerController::StaticClass();
}
