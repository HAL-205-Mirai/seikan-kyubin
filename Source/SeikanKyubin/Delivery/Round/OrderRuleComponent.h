#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "FlightShipEvents.h"
#include "OrderRuleComponent.generated.h"

class APawn;
class UCargoRule;
class UDeliveryEventsComponent;
class UOrderBoardComponent;
struct FDeliveryFact;

/**
 * Runs the rule of every carried order on its ship's speed and contacts, from the pickup until the cargo leaves the ship
 * (delivered, launched or dropped). A failure publishes Order.RuleFailed; the order stays deliverable.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderRuleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOrderRuleComponent();

	/** The rule of the order Ship carries now; null when it carries none with a rule. */
	const UCargoRule* FindCarriedRule(const APawn& Ship) const;

	/** Steps every carried rule by DeltaS of game time at its ship's current speed. */
	void Advance(float DeltaS);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FCarriedRule
	{
		FOrderId OrderId;
		TWeakObjectPtr<APawn> Ship;
	};

	void HandleFact(const FDeliveryFact& Fact);

	// ponytail: a dynamic delegate names no sender, so one contact reaches every carried rule; one listener per ship if a second ship carries cargo.
	UFUNCTION()
	void HandleShipContact(const FFlightContactEvent& Contact);

	UCargoRule* FindRuleOfOrder(FOrderId OrderId) const;

	TArray<FCarriedRule> Carried;
	TWeakObjectPtr<UOrderBoardComponent> Board;
	TWeakObjectPtr<UDeliveryEventsComponent> Events;
	FDelegateHandle FactHandle;
};
