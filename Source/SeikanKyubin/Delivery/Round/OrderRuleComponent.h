#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "FlightShipEvents.h"
#include "OrderRuleComponent.generated.h"

class APawn;
class UCargoReceiverComponent;
class UCargoRule;
class UDeliveryEventsComponent;
class UDeliveryOrder;
class UOrderBoardComponent;
struct FDeliveryFact;

/** The expressway help on a ship one frame, which a Max Speed sample leaves out. */
struct FOrderFlightAssist
{
	/** The expressway carries the ship along its corridor. */
	bool bRiding = false;
	/** The flow still rides: the same help, named on its own so a fade is never mistaken for free flight. */
	bool bRideFlow = false;
	FVector FlowCarryMs = FVector::ZeroVector;
	FVector PullCarryMs = FVector::ZeroVector;
	FVector StrafeCarryMs = FVector::ZeroVector;
};

/** The assist state of Ship this frame; a pawn without an expressway rider is free flight. */
SEIKANKYUBIN_API FOrderFlightAssist ReadOrderFlightAssist(const APawn& Ship);

/** True when nothing helps the ship: no ride, no ride flow, and no carry left over from one. */
SEIKANKYUBIN_API bool IsOrderFlightAssistFree(const FOrderFlightAssist& Assist);

/** One sample of Order's Max Speed record from Ship now: an eligible flight raises the record, never lowers it. */
SEIKANKYUBIN_API void SampleOrderObjective(const APawn& Ship, UDeliveryOrder& Order);

/**
 * Runs the rule of every carried order on its ship's speed and contacts, from the pickup until the cargo leaves the ship
 * (delivered, launched or dropped). A failure publishes Order.RuleFailed; the order stays deliverable. A normal cargo
 * received by a planet reaches every carried rule; the step to CanDeliver publishes Order.RuleSatisfied. It also records
 * the speed of carried orders with a speed objective, even when the cargo has no rule.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderRuleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOrderRuleComponent();

	/** The rule of the order Ship carries now; null when it carries none with a rule. */
	const UCargoRule* FindCarriedRule(const APawn& Ship) const;

	/** The order Ship carries now; null when it carries none. */
	const UDeliveryOrder* FindCarriedOrder(const APawn& Ship) const;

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
	void HandleCargoReceived(const UCargoReceiverComponent& Receiver, const FVector& HitDirection);

	// ponytail: a dynamic delegate names no sender, so one contact reaches every carried rule; one listener per ship if a second ship carries cargo.
	UFUNCTION()
	void HandleShipContact(const FFlightContactEvent& Contact);

	UCargoRule* FindRuleOfOrder(FOrderId OrderId) const;

	TArray<FCarriedRule> Carried;
	TWeakObjectPtr<UOrderBoardComponent> Board;
	TWeakObjectPtr<UDeliveryEventsComponent> Events;
	FDelegateHandle FactHandle;
	FDelegateHandle CargoReceivedHandle;
};
