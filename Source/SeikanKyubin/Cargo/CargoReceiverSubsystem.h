#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CargoReceiverSubsystem.generated.h"

class UCargoReceiverComponent;

/** Fires when any receiver of the world receives a cargo. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAnyCargoReceived, const UCargoReceiverComponent& /*Receiver*/, const FVector& /*HitDirection*/);

/** Fires once when a receiver's satisfaction first reaches its target; again only after a reset. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnAnyReceiverSatisfied, const UCargoReceiverComponent& /*Receiver*/);

/** The cargo receivers of one world, so a launch can find the targets that still accept cargo. */
UCLASS()
class SEIKANKYUBIN_API UCargoReceiverSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(UCargoReceiverComponent& Receiver);
	void Unregister(UCargoReceiverComponent& Receiver);

	/** The live receivers; entries that were destroyed are skipped. */
	TArray<UCargoReceiverComponent*> GetReceivers() const;

	void ResetAllSatisfaction();

	FOnAnyCargoReceived OnAnyCargoReceived;
	FOnAnyReceiverSatisfied OnAnyReceiverSatisfied;

private:
	TArray<TWeakObjectPtr<UCargoReceiverComponent>> Receivers;
};
