#include "Cargo/CargoReceiverSubsystem.h"

#include "Cargo/CargoReceiverComponent.h"

void UCargoReceiverSubsystem::Register(UCargoReceiverComponent& Receiver)
{
	Receivers.AddUnique(&Receiver);
}

void UCargoReceiverSubsystem::Unregister(UCargoReceiverComponent& Receiver)
{
	Receivers.Remove(&Receiver);
}

TArray<UCargoReceiverComponent*> UCargoReceiverSubsystem::GetReceivers() const
{
	TArray<UCargoReceiverComponent*> Live;
	for (const TWeakObjectPtr<UCargoReceiverComponent>& Receiver : Receivers)
	{
		if (UCargoReceiverComponent* Pointer = Receiver.Get())
		{
			Live.Add(Pointer);
		}
	}
	return Live;
}

void UCargoReceiverSubsystem::ResetAllSatisfaction()
{
	for (UCargoReceiverComponent* Receiver : GetReceivers())
	{
		Receiver->ResetSatisfaction();
	}
}
