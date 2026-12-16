#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"
#include "Progression/SKKBProgressionComponent.h"

#if !UE_BUILD_SHIPPING

namespace
{
	void AddOrderCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: skkb.Delivery.AddOrder <CargoType>"));
			return;
		}
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("skkb.Delivery.AddOrder: PIE or a game world only"));
			return;
		}
		AGameStateBase* GameState = World->GetGameState();
		UOrderDirectorComponent* Director = GameState ? GameState->FindComponentByClass<UOrderDirectorComponent>() : nullptr;
		UOrderBoardComponent* Board = GameState ? GameState->FindComponentByClass<UOrderBoardComponent>() : nullptr;
		if (!Director || !Board || !Director->GetConfig())
		{
			Out.Logf(TEXT("skkb.Delivery.AddOrder: no order director in this world"));
			return;
		}

		TArray<const UCargoTypeDefinition*> Cargos;
		for (const FSystemOrderSettings& Settings : Director->GetConfig()->Systems)
		{
			for (const FWeightedOrderStrategy& Entry : Settings.Strategies)
			{
				const UCargoTypeDefinition* Cargo = Entry.Strategy ? Entry.Strategy->CargoType.Get() : nullptr;
				if (Cargo)
				{
					Cargos.AddUnique(Cargo);
				}
			}
		}
		const UCargoTypeDefinition* const* Found = Cargos.FindByPredicate([&Args](const UCargoTypeDefinition* Cargo)
		{
			return ProgressionDebug::CargoName(*Cargo).Equals(Args[0], ESearchCase::IgnoreCase);
		});
		if (!Found)
		{
			const FString Names = FString::JoinBy(Cargos, TEXT(", "),
				[](const UCargoTypeDefinition* Cargo) { return ProgressionDebug::CargoName(*Cargo); });
			Out.Logf(TEXT("skkb.Delivery.AddOrder: no cargo named %s; cargos: %s"), *Args[0], *Names);
			return;
		}

		const UCargoTypeDefinition* Match = *Found;
		const FString CargoName = ProgressionDebug::CargoName(*Match);
		FOrderId Id;
		if (!Director->AddOrderOfCargo(*Match, Id))
		{
			Out.Logf(TEXT("skkb.Delivery.AddOrder: %s made no order"), *CargoName);
			return;
		}
		const UDeliveryOrder* Order = Board->FindOrder(Id);
		const FDeliveryPlaceRef& Pickup = Order->GetPickupPlace();
		const FString Destinations = FString::JoinBy(Order->GetDestinations(), TEXT(", "),
			[](const FDeliveryDestination& Destination)
			{
				return FString::Printf(TEXT("%s/%s"), *Destination.Place.SystemId.ToString(),
					*Destination.Place.PlanetId.ToString());
			});
		Out.Logf(TEXT("skkb.Delivery.AddOrder: order %d %s %s/%s -> %s"), Id.Value, *CargoName,
			*Pickup.SystemId.ToString(), *Pickup.PlanetId.ToString(), *Destinations);
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice AddOrderConsoleCommand(
		TEXT("skkb.Delivery.AddOrder"),
		TEXT("skkb.Delivery.AddOrder <CargoType>: adds an order of this cargo on the game state's order board, ")
		TEXT("ignoring the cargo lock; lists the cargo names when the name is unknown."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&AddOrderCommand));
}

#endif
