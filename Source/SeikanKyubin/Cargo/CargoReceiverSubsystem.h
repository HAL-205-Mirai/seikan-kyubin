#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CargoReceiverSubsystem.generated.h"

class UCargoReceiverComponent;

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

private:
	TArray<TWeakObjectPtr<UCargoReceiverComponent>> Receivers;
};
