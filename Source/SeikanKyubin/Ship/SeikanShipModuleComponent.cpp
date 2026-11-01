#include "Ship/SeikanShipModuleComponent.h"

#include "Ship/SeikanShipPawn.h"

void USeikanShipModuleComponent::OnRegister()
{
	Super::OnRegister();

	if (ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner()))
	{
		Ship->RegisterModule(this);
	}
	else
	{
		WarnNotAShip();
	}
}

void USeikanShipModuleComponent::OnUnregister()
{
	Super::OnUnregister();

	if (ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner()))
	{
		Ship->UnregisterModule(this);
	}
	else
	{
		WarnNotAShip();
	}
}

void USeikanShipModuleComponent::BindForShip(UEnhancedInputComponent* Input)
{
	++BindCount;
	BindShipInput(Input);
}

void USeikanShipModuleComponent::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
}

void USeikanShipModuleComponent::WarnNotAShip()
{
	if (bWarnedNotAShip)
	{
		return;
	}
	bWarnedNotAShip = true;
	UE_LOG(LogTemp, Warning,
		TEXT("%s: the owner %s is not a SeikanShipPawn; the module's input contexts and bindings are not used. Attach the module to an ASeikanShipPawn."),
		*GetName(), *GetNameSafe(GetOwner()));
}
