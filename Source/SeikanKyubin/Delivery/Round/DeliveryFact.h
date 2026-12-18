#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoItem.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagContainer.h"

/** One thing that happened in a delivery round; Type is one of DeliveryTags. */
struct FDeliveryFact
{
	FGameplayTag Type;
	TWeakObjectPtr<APawn> Ship;
	FOrderId OrderId;
	TWeakObjectPtr<const UCargoTypeDefinition> CargoType;
	FDeliveryPlaceRef Place;
	FVector Location = FVector::ZeroVector;
	double TimeS = 0.0;
	/** Set on Cargo.Delivered: whether the order met its cargo's rule. */
	ECargoRuleResult RuleResult = ECargoRuleResult::NoRule;
	/** Set on Cargo.Delivered to the route the cargo used. */
	EDestinationKind DeliveryMethod = EDestinationKind::ShipArrival;
	/** Set on Cargo.Delivered for a gate impact or a fulfilled Max Speed or Average Speed objective. */
	bool bPerfect = false;
	/** Set on Cargo.Launched to identify the exact shot and the item it took from the hold. */
	uint64 ShotId = 0;
	FCargoItemId CargoItemId;
	bool bInitialRoundOffer = false;

	/** A failed cargo rule wins over a perfect delivery. */
	EDeliveryOutcome GetOutcome() const
	{
		if (RuleResult == ECargoRuleResult::Failed)
		{
			return EDeliveryOutcome::Failed;
		}
		return bPerfect ? EDeliveryOutcome::Perfect : EDeliveryOutcome::Normal;
	}
};

/** Location defaults to the ship's, or zero without a ship; TimeS is the world's time. */
inline FDeliveryFact MakeDeliveryFact(const UWorld* World, const FGameplayTag& Type, APawn* Ship, FOrderId OrderId,
	const UCargoTypeDefinition* CargoType, const FDeliveryPlaceRef& Place, const TOptional<FVector>& Location = {})
{
	FDeliveryFact Fact;
	Fact.Type = Type;
	Fact.Ship = Ship;
	Fact.OrderId = OrderId;
	Fact.CargoType = CargoType;
	Fact.Place = Place;
	Fact.Location = Location.Get(Ship ? Ship->GetActorLocation() : FVector::ZeroVector);
	Fact.TimeS = World ? World->GetTimeSeconds() : 0.0;
	return Fact;
}
