#include "Flight/Game/FCSGameMode.h"

#include "Flight/Game/FCSPlayerController.h"
#include "Ship/SeikanShipPawn.h"

AFCSGameMode::AFCSGameMode()
{
	DefaultPawnClass = ASeikanShipPawn::StaticClass();
	PlayerControllerClass = AFCSPlayerController::StaticClass();
}
