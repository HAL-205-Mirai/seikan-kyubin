#include "Cargo/CargoReceiverComponent.h"

#include "Cargo/CargoReceiverSubsystem.h"
#include "Engine/World.h"

void UCargoReceiverComponent::Configure(EPlanetColour InColour, int32 InSatisfactionTarget, float InSurfaceRadiusCm)
{
	Colour = InColour;
	SatisfactionTarget = InSatisfactionTarget;
	SurfaceRadiusCm = InSurfaceRadiusCm;
}

bool UCargoReceiverComponent::AcceptsCargo() const
{
	return Colour != EPlanetColour::None && Satisfaction + InFlight < SatisfactionTarget;
}

bool UCargoReceiverComponent::TryReserve()
{
	if (!AcceptsCargo())
	{
		return false;
	}
	++InFlight;
	return true;
}

void UCargoReceiverComponent::Receive(const FVector& HitDirection)
{
	InFlight = FMath::Max(InFlight - 1, 0);
	const bool bWasBelowTarget = Satisfaction < SatisfactionTarget;
	Satisfaction = FMath::Min(Satisfaction + 1, SatisfactionTarget);
	OnCargoReceived.Broadcast(HitDirection);
	if (const UWorld* World = GetWorld())
	{
		if (UCargoReceiverSubsystem* Subsystem = World->GetSubsystem<UCargoReceiverSubsystem>())
		{
			Subsystem->OnAnyCargoReceived.Broadcast(*this, HitDirection);
			if (bWasBelowTarget && Satisfaction == SatisfactionTarget)
			{
				Subsystem->OnAnyReceiverSatisfied.Broadcast(*this);
			}
		}
	}
}

void UCargoReceiverComponent::Release()
{
	InFlight = FMath::Max(InFlight - 1, 0);
}

void UCargoReceiverComponent::ResetSatisfaction()
{
	Satisfaction = 0;
}

void UCargoReceiverComponent::OnRegister()
{
	Super::OnRegister();
	if (UWorld* World = GetWorld())
	{
		if (UCargoReceiverSubsystem* Subsystem = World->GetSubsystem<UCargoReceiverSubsystem>())
		{
			Subsystem->Register(*this);
		}
	}
}

void UCargoReceiverComponent::OnUnregister()
{
	if (UWorld* World = GetWorld())
	{
		if (UCargoReceiverSubsystem* Subsystem = World->GetSubsystem<UCargoReceiverSubsystem>())
		{
			Subsystem->Unregister(*this);
		}
	}
	Super::OnUnregister();
}
