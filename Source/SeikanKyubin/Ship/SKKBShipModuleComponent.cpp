#include "Ship/SKKBShipModuleComponent.h"

#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"

DEFINE_LOG_CATEGORY(LogSKKBShip);

void USKKBShipModuleComponent::OnRegister()
{
	Super::OnRegister();

	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->RegisterModule(this);
	}
	else
	{
		WarnNotAShip();
	}
}

void USKKBShipModuleComponent::OnUnregister()
{
	Super::OnUnregister();

	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->UnregisterModule(this);
	}
	else
	{
		WarnNotAShip();
	}
}

void USKKBShipModuleComponent::BindForShip(UEnhancedInputComponent* Input)
{
#if WITH_DEV_AUTOMATION_TESTS
	++BindCount;
#endif
	BindShipInput(Input);
}

void USKKBShipModuleComponent::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
}

void USKKBShipModuleComponent::WarnNotAShip()
{
	if (bWarnedNotAShip)
	{
		return;
	}
	bWarnedNotAShip = true;
	UE_LOG(LogSKKBShip, Warning,
		TEXT("%s: the owner %s is not an SKKBShipPawn; the module's input contexts and bindings are not used. Attach the module to an ASKKBShipPawn."),
		*GetName(), *GetNameSafe(GetOwner()));
}
