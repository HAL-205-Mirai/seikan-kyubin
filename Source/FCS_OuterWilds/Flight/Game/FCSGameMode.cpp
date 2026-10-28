#include "Flight/Game/FCSGameMode.h"

#include "Flight/Game/FCSPlayerController.h"
#include "Flight/Ship/ShipPawn.h"

AFCSGameMode::AFCSGameMode()
{
	DefaultPawnClass = AShipPawn::StaticClass();
	PlayerControllerClass = AFCSPlayerController::StaticClass();
}
