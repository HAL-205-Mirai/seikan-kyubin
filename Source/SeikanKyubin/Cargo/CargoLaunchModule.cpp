#include "Cargo/CargoLaunchModule.h"

#include "Cargo/CargoRing.h"
#include "EnhancedInputComponent.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Ship/SeikanShipPawn.h"

FVector UCargoLaunchModule::GetAimPoint() const
{
	const AFlightShipPawn* Ship = CastChecked<AFlightShipPawn>(GetOwner());
	const double DistanceCm = AimDistanceM * 100.0;
	const AFCSPlayerController* Controller = Cast<AFCSPlayerController>(Ship->GetController());
	if (Controller && Controller->IsAimHeld())
	{
		FVector Eye;
		FRotator View;
		Controller->GetPlayerViewPoint(Eye, View);
		return Eye + View.Vector() * DistanceCm;
	}
	const USceneComponent* Visual = Ship->GetVisualRoot();
	return Visual->GetComponentLocation() + Visual->GetForwardVector() * DistanceCm;
}

void UCargoLaunchModule::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
	if (LaunchAction)
	{
		Input->BindAction(LaunchAction, ETriggerEvent::Triggered, this, &UCargoLaunchModule::QueueLaunchAtAimPoint);
	}
}

void UCargoLaunchModule::QueueLaunchAtAimPoint()
{
	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr)
	{
		Ring->QueueLaunch(GetAimPoint());
	}
}
