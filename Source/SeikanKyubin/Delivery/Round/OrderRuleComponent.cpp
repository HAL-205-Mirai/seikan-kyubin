#include "Delivery/Round/OrderRuleComponent.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "FlightShipPawn.h"
#include "GameFramework/Pawn.h"

namespace OrderRulePrivate
{
	float SpeedOfShipMs(const APawn& Ship)
	{
		if (const AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(&Ship))
		{
			return FlightShip->GetTelemetry().SpeedMs;
		}
		constexpr float CentimetresPerMetre = 100.f;
		return static_cast<float>(Ship.GetVelocity().Size()) / CentimetresPerMetre;
	}
}

UOrderRuleComponent::UOrderRuleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

const UCargoRule* UOrderRuleComponent::FindCarriedRule(const APawn& Ship) const
{
	for (const FCarriedRule& Entry : Carried)
	{
		if (Entry.Ship.Get() == &Ship)
		{
			return FindRuleOfOrder(Entry.OrderId);
		}
	}
	return nullptr;
}

void UOrderRuleComponent::Advance(float DeltaS)
{
	for (const FCarriedRule& Entry : TArray<FCarriedRule>(Carried))
	{
		APawn* Ship = Entry.Ship.Get();
		UCargoRule* Rule = FindRuleOfOrder(Entry.OrderId);
		if (!Ship || !Rule || !Rule->Sample(OrderRulePrivate::SpeedOfShipMs(*Ship), DeltaS))
		{
			continue;
		}
		const UDeliveryOrder* Order = Board->FindOrder(Entry.OrderId);
		if (UDeliveryEventsComponent* RoundEvents = Events.Get())
		{
			RoundEvents->Publish(MakeDeliveryFact(GetWorld(), DeliveryTags::OrderRuleFailed, Ship, Entry.OrderId,
				Order->GetCargoType(), Order->GetPickupPlace()));
		}
	}
}

void UOrderRuleComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Advance(DeltaTime);
}

void UOrderRuleComponent::BeginPlay()
{
	Super::BeginPlay();

	Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	Events = GetOwner()->FindComponentByClass<UDeliveryEventsComponent>();
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		FactHandle = RoundEvents->OnFact.AddUObject(this, &UOrderRuleComponent::HandleFact);
	}
}

void UOrderRuleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		RoundEvents->OnFact.Remove(FactHandle);
	}
	for (const FCarriedRule& Entry : Carried)
	{
		if (AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(Entry.Ship.Get()))
		{
			FlightShip->OnContact.RemoveDynamic(this, &UOrderRuleComponent::HandleShipContact);
		}
	}
	Carried.Reset();
	Super::EndPlay(EndPlayReason);
}

void UOrderRuleComponent::HandleFact(const FDeliveryFact& Fact)
{
	if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		const UDeliveryOrder* Order = Board.IsValid() ? Board->FindOrder(Fact.OrderId) : nullptr;
		if (!Order || Fact.ShotId == 0 || Order->GetActiveShotId() != Fact.ShotId)
		{
			return;
		}
	}
	if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		if (UCargoRule* Rule = FindRuleOfOrder(Fact.OrderId))
		{
			Rule->Begin();
			Carried.Add({ Fact.OrderId, Fact.Ship });
			if (AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(Fact.Ship.Get()))
			{
				FlightShip->OnContact.AddUniqueDynamic(this, &UOrderRuleComponent::HandleShipContact);
			}
		}
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered || Fact.Type == DeliveryTags::CargoLaunched
		|| Fact.Type == DeliveryTags::CargoDropped || Fact.Type == DeliveryTags::OrderWithdrawn)
	{
		Carried.RemoveAll([&Fact](const FCarriedRule& Entry) { return Entry.OrderId == Fact.OrderId; });
	}
}

void UOrderRuleComponent::HandleShipContact(const FFlightContactEvent& Contact)
{
	for (const FCarriedRule& Entry : Carried)
	{
		if (UCargoRule* Rule = FindRuleOfOrder(Entry.OrderId))
		{
			Rule->NotifyContact();
		}
	}
}

UCargoRule* UOrderRuleComponent::FindRuleOfOrder(FOrderId OrderId) const
{
	const UDeliveryOrder* Order = Board.IsValid() ? Board->FindOrder(OrderId) : nullptr;
	return Order ? Order->GetRule() : nullptr;
}
