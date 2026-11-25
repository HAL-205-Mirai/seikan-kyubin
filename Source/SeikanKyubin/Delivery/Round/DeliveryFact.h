#pragma once

#include "CoreMinimal.h"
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
