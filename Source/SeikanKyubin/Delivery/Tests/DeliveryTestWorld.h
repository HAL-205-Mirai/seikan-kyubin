#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

/** The delivery specs' bare world (no game mode, no player) and the round components on one holder actor. */
namespace DeliveryTest
{
	struct FRound
	{
		UDeliveryEventsComponent* Events = nullptr;
		UOrderBoardComponent* Board = nullptr;
		UDeliveryRouterComponent* Router = nullptr;
		UCargoShotComponent* Shots = nullptr;
	};

	inline FDeliveryPlaceRef MakePlace(FName PlanetId)
	{
		return { TEXT("DA_StellarSystem_Test"), PlanetId };
	}

	inline FDeliveryDestination MakeShipArrival(FName PlanetId)
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::ShipArrival;
		Destination.Place = MakePlace(PlanetId);
		return Destination;
	}

	inline FDeliveryDestination MakeGateShot(FName SystemId, FName PlanetId)
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::GateShot;
		Destination.Place = { SystemId, PlanetId };
		return Destination;
	}

	template <typename ComponentType>
	ComponentType* AddComponent(AActor& Holder)
	{
		ComponentType* Component = NewObject<ComponentType>(&Holder);
		Component->RegisterComponent();
		return Component;
	}

	inline FRound SpawnRound(UWorld* World)
	{
		AActor* Holder = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (!Holder)
		{
			return {};
		}
		FRound Round;
		Round.Events = AddComponent<UDeliveryEventsComponent>(*Holder);
		Round.Board = AddComponent<UOrderBoardComponent>(*Holder);
		Round.Router = AddComponent<UDeliveryRouterComponent>(*Holder);
		Round.Shots = AddComponent<UCargoShotComponent>(*Holder);
		return Round;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
