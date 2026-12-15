#include "UI/Hud/SKKBHudOrderFrame.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Score/SKKBScoreComponent.h"
#include "Stellar/StellarSystemActor.h"

namespace
{
	FText Dash()
	{
		return FText::FromString(TEXT("—"));
	}

	const FDeliveryDestination* FindShownDestination(const UDeliveryOrder& Order)
	{
		const TArray<FDeliveryDestination>& Destinations = Order.GetDestinations();
		for (const FDeliveryDestination& Destination : Destinations)
		{
			if (!Destination.bServed)
			{
				return &Destination;
			}
		}
		return Destinations.IsEmpty() ? nullptr : &Destinations.Last();
	}
}

FText SKKBHudOrder::ConditionText(const UDeliveryOrder& Order)
{
	if (const UCargoRule* Rule = Order.GetRule())
	{
		const FHudSpeedRequirement Requirement = Rule->HudRequirement();
		if (!Requirement.TitleText.IsEmpty())
		{
			return Requirement.TitleText;
		}
	}
	return Dash();
}

TOptional<FSKKBHudOrderSettlement> SKKBHudOrder::AddDeliveries(const FSKKBScoreDrain& Drain, TOptional<FSKKBHudOrderSettlement> Seen)
{
	for (const FSKKBScoreNotice& Notice : Drain.Notices)
	{
		if (Notice.Type == FSKKBScoreNotice::EType::Event && Notice.Event.Kind == ESKKBScoreEventKind::Delivery)
		{
			FSKKBHudOrderSettlement& Settlement = Seen.IsSet() ? Seen.GetValue() : Seen.Emplace();
			Settlement.Sum += Notice.Event.Base;
			Settlement.Scale = Notice.Event.Scale;
			Settlement.PenaltyScale = Notice.Event.PenaltyScale;
			Settlement.BasePoints = Notice.Event.Scale > 0.f ? Notice.Event.Base / Notice.Event.Scale : 0.f;
		}
	}
	return Seen;
}

FSKKBHudOrderContent FSKKBHudOrderTracker::ReadContent(const UWorld* World, const UDeliveryOrder& Order)
{
	FSKKBHudOrderContent Content;
	if (const UCargoTypeDefinition* Cargo = Order.GetCargoType())
	{
		Content.CargoName = Cargo->DisplayName;
		Content.Icon = Cargo->HudIcon;
	}
	if (const FDeliveryDestination* Destination = FindShownDestination(Order))
	{
		if (!bHasCachedPlace || CachedPlace != Destination->Place)
		{
			CachedPlace = Destination->Place;
			CachedPlaceName = AStellarSystemActor::FindPlanetDisplayNameInWorld(World, CachedPlace.SystemId, CachedPlace.PlanetId);
			bHasCachedPlace = true;
		}
		Content.Destination = CachedPlaceName;
	}
	Content.Condition = SKKBHudOrder::ConditionText(Order);
	Content.bDestinationSealed = Order.GetRule() && !Order.GetRule()->CanDeliver();
	return Content;
}

void FSKKBHudOrderTracker::StopTracking()
{
	Tracked.Reset();
	Seen.Reset();
	bAwaitingSum = false;
	WaitedTicks = 0;
	bHasCachedPlace = false;
}

FSKKBHudOrderFrame FSKKBHudOrderTracker::Update(const UWorld* World, const UDeliveryOrder* Carried, TConstArrayView<TObjectPtr<UDeliveryOrder>> BoardOrders, const FSKKBScoreDrain& Drain)
{
	FSKKBHudOrderFrame Frame;
	if (Tracked.IsValid())
	{
		Seen = SKKBHudOrder::AddDeliveries(Drain, Seen);
	}

	const UDeliveryOrder* Effective = Carried;
	const bool bTrackedOnBoard = BoardOrders.ContainsByPredicate([this](const UDeliveryOrder* Order) { return Order == Tracked.Get(); });
	if (!Effective && bTrackedOnBoard && Tracked->GetState() == EOrderState::Carrying)
	{
		Effective = Tracked.Get();
	}
	if (!bAwaitingSum && Effective != Tracked.Get())
	{
		const bool bDelivered = Tracked.IsValid() && Tracked->GetState() == EOrderState::Completed;
		if (bDelivered)
		{
			bAwaitingSum = true;
			WaitedTicks = 0;
		}
		else
		{
			StopTracking();
			Tracked = Effective;
		}
	}

	if (bAwaitingSum)
	{
		++WaitedTicks;
		if (Seen.IsSet() || WaitedTicks > MaxWaitTicks)
		{
			Frame.bDelivered = true;
			Frame.Settlement = Seen;
			Frame.Content = LastContent;
			StopTracking();
			return Frame;
		}
		Frame.bHasOrder = true;
		Frame.Content = LastContent;
		return Frame;
	}
	if (Tracked.IsValid())
	{
		LastContent = ReadContent(World, *Tracked);
		Frame.bHasOrder = true;
		Frame.Content = LastContent;
	}
	return Frame;
}
