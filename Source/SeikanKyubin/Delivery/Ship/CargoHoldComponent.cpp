#include "Delivery/Ship/CargoHoldComponent.h"

#include "Algo/Count.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Engine/World.h"
#include "FlightShipPawn.h"
#include "GameFramework/GameStateBase.h"

UCargoHoldComponent::UCargoHoldComponent()
{
	Layout.Add(DeliveryTags::CargoSlotSpecial, 1);
}

bool UCargoHoldComponent::CanAccept(const UCargoTypeDefinition* Type) const
{
	const int32* Capacity = Type ? Layout.Find(Type->SlotTag) : nullptr;
	if (!Capacity)
	{
		return false;
	}
	const int32 Used = Algo::CountIf(Items, [Type](const FCargoItem& Item)
	{
		return Item.Type && Item.Type->SlotTag == Type->SlotTag;
	});
	return Used < *Capacity;
}

FCargoItemId UCargoHoldComponent::Load(const UCargoTypeDefinition* Type, FOrderId OrderId, const FDeliveryPlaceRef& At)
{
	FCargoItem& Item = Items.AddDefaulted_GetRef();
	Item.Id = FCargoItemId{ NextItemValue++ };
	Item.Type = Type;
	Item.OrderId = OrderId;
	if (ICargoCarrierVisual* CarrierVisual = Visual.GetInterface())
	{
		CarrierVisual->AttachCargo(Item, At);
	}
	return Item.Id;
}

bool UCargoHoldComponent::Unload(FOrderId OrderId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At, FCargoItemId ItemId)
{
	bool bRemoved = false;
	for (int32 Index = Items.Num() - 1; Index >= 0; --Index)
	{
		if (Items[Index].OrderId != OrderId || (ItemId.IsValid() && Items[Index].Id != ItemId))
		{
			continue;
		}
		if (ICargoCarrierVisual* CarrierVisual = Visual.GetInterface())
		{
			CarrierVisual->DetachCargo(Items[Index].Id, Reason, At);
		}
		Items.RemoveAt(Index);
		bRemoved = true;
	}
	return bRemoved;
}

const FCargoItem* UCargoHoldComponent::FindItemOfOrder(FOrderId OrderId) const
{
	return Items.FindByPredicate([OrderId](const FCargoItem& Item) { return Item.OrderId == OrderId; });
}

void UCargoHoldComponent::HandleFact(const FDeliveryFact& Fact)
{
	// A withdrawal names no ship: the board does not know who carries the order.
	if (Fact.Type == DeliveryTags::OrderWithdrawn)
	{
		Unload(Fact.OrderId, ECargoDetachReason::Withdrawn, Fact.Place);
		return;
	}
	if (Fact.Ship.Get() != GetOwner())
	{
		return;
	}
	if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		Load(Fact.CargoType.Get(), Fact.OrderId, Fact.Place);
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		Unload(Fact.OrderId, ECargoDetachReason::Delivered, Fact.Place);
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		Unload(Fact.OrderId, ECargoDetachReason::Dropped, Fact.Place);
	}
	else if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		Unload(Fact.OrderId, ECargoDetachReason::Launched, Fact.Place, Fact.CargoItemId);
	}
}

void UCargoHoldComponent::BeginPlay()
{
	Super::BeginPlay();

	Visual = TScriptInterface<ICargoCarrierVisual>(GetOwner()->FindComponentByInterface(UCargoCarrierVisual::StaticClass()));

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	Events = GameState ? GameState->FindComponentByClass<UDeliveryEventsComponent>() : nullptr;
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		FactHandle = RoundEvents->OnFact.AddUObject(this, &UCargoHoldComponent::HandleFact);
	}
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnReset.AddDynamic(this, &UCargoHoldComponent::HandleOwnerReset);
	}
}

void UCargoHoldComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		RoundEvents->OnFact.Remove(FactHandle);
	}
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnReset.RemoveDynamic(this, &UCargoHoldComponent::HandleOwnerReset);
	}
	Super::EndPlay(EndPlayReason);
}

void UCargoHoldComponent::HandleOwnerReset()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	UOrderBoardComponent* Board = GameState ? GameState->FindComponentByClass<UOrderBoardComponent>() : nullptr;
	if (!Board)
	{
		return;
	}
	const TArray<FCargoItem> HeldItems = Items;
	for (const FCargoItem& Item : HeldItems)
	{
		Board->ReturnToOffered(Item.OrderId, Cast<APawn>(GetOwner()));
	}
	if (UCargoShotComponent* CargoShots = GameState->FindComponentByClass<UCargoShotComponent>())
	{
		CargoShots->CancelShotsOf(Cast<APawn>(GetOwner()));
	}
}
