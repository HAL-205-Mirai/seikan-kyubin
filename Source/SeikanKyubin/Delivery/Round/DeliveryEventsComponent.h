#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Round/DeliveryFact.h"
#include "DeliveryEventsComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnDeliveryFact, const FDeliveryFact&);

/** Passes each delivery fact to every subscriber as it happens; keeps no history. */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UDeliveryEventsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Publish(const FDeliveryFact& Fact);

	FOnDeliveryFact OnFact;
};
