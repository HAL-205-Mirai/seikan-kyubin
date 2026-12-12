#include "Delivery/Round/OrderRuleComponent.h"

#include "Cargo/CargoReceiverSubsystem.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "FlightShipPawn.h"
#include "GameFramework/Pawn.h"
#include "Ship/SKKBShipReasons.h"

namespace OrderRulePrivate
{
	/** A carry under this size is spent: the rider component leaves its own leftovers at the same scale. */
	constexpr float AssistCarryEpsilonMs = 0.5f;

	float SpeedOfShipMs(const APawn& Ship)
	{
		if (const AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(&Ship))
		{
			return FlightShip->GetTelemetry().SpeedMs;
		}
		constexpr float CentimetresPerMetre = 100.f;
		return static_cast<float>(Ship.GetVelocity().Size()) / CentimetresPerMetre;
	}

	bool IsRidingExpressway(const APawn& Ship)
	{
		const USKKBExpresswayRiderComponent* Rider = Ship.FindComponentByClass<USKKBExpresswayRiderComponent>();
		return Rider && (Rider->GetRide() == ESKKBExpresswayRide::Riding || Rider->GetFlow() == ESKKBExpresswayFlow::Ride);
	}
}

FOrderFlightAssist ReadOrderFlightAssist(const APawn& Ship)
{
	FOrderFlightAssist Assist;
	const USKKBExpresswayRiderComponent* Rider = Ship.FindComponentByClass<USKKBExpresswayRiderComponent>();
	if (!Rider)
	{
		return Assist;
	}
	Assist.bRiding = Rider->GetRide() == ESKKBExpresswayRide::Riding;
	Assist.bRideFlow = Rider->GetFlow() == ESKKBExpresswayFlow::Ride;
	// The carries outlive the ride: a gate or side exit's fade, and the pull of a capture outside the corridor.
	if (const AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(&Ship))
	{
		Assist.FlowCarryMs = FlightShip->GetCarryVelocity(SKKBShipReasons::ExpresswayFlow);
		Assist.PullCarryMs = FlightShip->GetCarryVelocity(SKKBShipReasons::ExpresswayPull);
		Assist.StrafeCarryMs = FlightShip->GetCarryVelocity(SKKBShipReasons::ExpresswayStrafe);
	}
	return Assist;
}

bool IsOrderFlightAssistFree(const FOrderFlightAssist& Assist)
{
	return !Assist.bRiding && !Assist.bRideFlow
		&& Assist.FlowCarryMs.Size() <= OrderRulePrivate::AssistCarryEpsilonMs
		&& Assist.PullCarryMs.Size() <= OrderRulePrivate::AssistCarryEpsilonMs
		&& Assist.StrafeCarryMs.Size() <= OrderRulePrivate::AssistCarryEpsilonMs;
}

void SampleOrderObjective(const APawn& Ship, UDeliveryOrder& Order)
{
	if (Order.GetObjective() != EOrderObjective::MaxSpeed || !IsOrderFlightAssistFree(ReadOrderFlightAssist(Ship)))
	{
		return;
	}
	Order.SampleMaxSpeed(OrderRulePrivate::SpeedOfShipMs(Ship));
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

const UDeliveryOrder* UOrderRuleComponent::FindCarriedOrder(const APawn& Ship) const
{
	for (const FCarriedRule& Entry : Carried)
	{
		if (Entry.Ship.Get() == &Ship)
		{
			return Board.IsValid() ? Board->FindOrder(Entry.OrderId) : nullptr;
		}
	}
	return nullptr;
}

void UOrderRuleComponent::Advance(float DeltaS)
{
	for (const FCarriedRule& Entry : TArray<FCarriedRule>(Carried))
	{
		APawn* Ship = Entry.Ship.Get();
		UDeliveryOrder* Order = Board.IsValid() ? Board->FindOrder(Entry.OrderId) : nullptr;
		if (!Ship || !Order)
		{
			continue;
		}
		const float SpeedMs = OrderRulePrivate::SpeedOfShipMs(*Ship);
		SampleOrderObjective(*Ship, *Order);
		// Average Speed pauses only in the corridor. The approach and exit carries still count.
		if (Order->GetObjective() == EOrderObjective::AverageSpeed && !OrderRulePrivate::IsRidingExpressway(*Ship))
		{
			Order->SampleAverageSpeed(SpeedMs, DeltaS);
		}
		UCargoRule* Rule = Order->GetRule();

		if (!Rule || !Rule->Sample(SpeedMs, DeltaS))
		{
			continue;
		}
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
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		CargoReceivedHandle = Receivers->OnAnyCargoReceived.AddUObject(this, &UOrderRuleComponent::HandleCargoReceived);
	}
}

void UOrderRuleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = Events.Get())
	{
		RoundEvents->OnFact.Remove(FactHandle);
	}
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		Receivers->OnAnyCargoReceived.Remove(CargoReceivedHandle);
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
		const UDeliveryOrder* Order = Board.IsValid() ? Board->FindOrder(Fact.OrderId) : nullptr;
		if (!Order)
		{
			return;
		}
		UCargoRule* Rule = Order->GetRule();
		if (Rule)
		{
			Rule->Begin();
		}
		// A speed objective records its flight even when the cargo has no rule.
		Carried.Add({ Fact.OrderId, Fact.Ship });
		if (Rule)
		{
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

void UOrderRuleComponent::HandleCargoReceived(const UCargoReceiverComponent& Receiver, const FVector& HitDirection)
{
	for (const FCarriedRule& Entry : TArray<FCarriedRule>(Carried))
	{
		UDeliveryOrder* Order = Board.IsValid() ? Board->FindOrder(Entry.OrderId) : nullptr;
		UCargoRule* Rule = Order ? Order->GetRule() : nullptr;
		if (!Rule)
		{
			continue;
		}
		const bool bCouldDeliver = Rule->CanDeliver();
		Rule->NotifyCargoReceived();
		if (bCouldDeliver || !Rule->CanDeliver())
		{
			continue;
		}
		if (UDeliveryEventsComponent* RoundEvents = Events.Get())
		{
			RoundEvents->Publish(MakeDeliveryFact(GetWorld(), DeliveryTags::OrderRuleSatisfied, Entry.Ship.Get(),
				Entry.OrderId, Order->GetCargoType(), Order->GetPickupPlace()));
		}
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
