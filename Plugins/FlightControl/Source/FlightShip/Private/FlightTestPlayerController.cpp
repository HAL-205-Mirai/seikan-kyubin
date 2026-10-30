#include "FlightTestPlayerController.h"

#include "FlightDebugHUD.h"
#include "FlightShipPawn.h"
#include "InputCoreTypes.h"

void AFlightTestPlayerController::ResetShipToSpawn()
{
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetPawn()); Ship && bHasSpawnTransform)
	{
		Ship->ResetTo(SpawnTransform);
	}
}

void AFlightTestPlayerController::ToggleFlightDebug()
{
	if (AFlightDebugHUD* FlightHUD = Cast<AFlightDebugHUD>(GetHUD()))
	{
		FlightHUD->ToggleFlightDebug();
	}
}

void AFlightTestPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (!bHasSpawnTransform)
	{
		if (const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(InPawn))
		{
			SpawnTransform = Ship->GetActorTransform();
			bHasSpawnTransform = true;
		}
	}
}

void AFlightTestPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
	{
		ToggleFlightDebug();
	}
	if (WasInputKeyJustPressed(EKeys::BackSpace) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		ResetShipToSpawn();
	}
}
