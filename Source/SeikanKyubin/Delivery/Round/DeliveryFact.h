#pragma once

#include "CoreMinimal.h"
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
};

/** Location is the ship's, or zero without a ship; TimeS is the world's time. */
inline FDeliveryFact MakeDeliveryFact(const UWorld* World, const FGameplayTag& Type, APawn* Ship, FOrderId OrderId,
	const UCargoTypeDefinition* CargoType, const FDeliveryPlaceRef& Place)
{
	FDeliveryFact Fact;
	Fact.Type = Type;
	Fact.Ship = Ship;
	Fact.OrderId = OrderId;
	Fact.CargoType = CargoType;
	Fact.Place = Place;
	Fact.Location = Ship ? Ship->GetActorLocation() : FVector::ZeroVector;
	Fact.TimeS = World ? World->GetTimeSeconds() : 0.0;
	return Fact;
}
