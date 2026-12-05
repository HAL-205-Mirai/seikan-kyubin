#include "Flight/Game/SKKBGameMode.h"

#include "Flight/Game/SKKBGameState.h"
#include "Flight/Game/SKKBHUD.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Ship/SKKBShipPawn.h"

ASKKBGameMode::ASKKBGameMode()
{
	DefaultPawnClass = ASKKBShipPawn::StaticClass();
	PlayerControllerClass = ASKKBPlayerController::StaticClass();
	GameStateClass = ASKKBGameState::StaticClass();
	HUDClass = ASKKBHUD::StaticClass();
}
