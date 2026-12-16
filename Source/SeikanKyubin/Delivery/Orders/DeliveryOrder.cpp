#include "Delivery/Orders/DeliveryOrder.h"

#include "Delivery/Orders/CargoTypeDefinition.h"

void UDeliveryOrder::Initialize(FOrderId InId, const UCargoTypeDefinition* InCargoType, const FDeliveryPlaceRef& InPickupPlace,
	const FDeliveryDestination& InDestination, EOrderObjective InObjective, float InTargetSpeedMs)
{
	Id = InId;
	State = EOrderState::Offered;
	ActiveShotId = 0;
	CargoType = InCargoType;
	PickupPlace = InPickupPlace;
	Destinations = { InDestination };
	Rule = InCargoType && InCargoType->RuleTemplate ? DuplicateObject(InCargoType->RuleTemplate.Get(), this) : nullptr;
	Objective = InObjective;
	TargetSpeedMs = InTargetSpeedMs;
	ResetSpeedRecord();
}

double UDeliveryOrder::GetAverageSpeedMs() const
{
	return AverageSpeedElapsedS > 0.0 ? AverageSpeedDistanceM / AverageSpeedElapsedS : 0.0;
}

bool UDeliveryOrder::IsObjectiveAchieved() const
{
	if (Objective == EOrderObjective::AverageSpeed)
	{
		return AverageSpeedElapsedS > 0.0 && GetAverageSpeedMs() >= TargetSpeedMs;
	}
	return Objective == EOrderObjective::MaxSpeed && SpeedRecordMs >= TargetSpeedMs;
}

void UDeliveryOrder::SampleMaxSpeed(float SpeedMs)
{
	if (Objective == EOrderObjective::MaxSpeed)
	{
		SpeedRecordMs = FMath::Max(SpeedRecordMs, SpeedMs);
	}
}

void UDeliveryOrder::SampleAverageSpeed(float SpeedMs, float DeltaS)
{
	if (Objective == EOrderObjective::AverageSpeed && DeltaS > 0.f)
	{
		AverageSpeedDistanceM += static_cast<double>(SpeedMs) * DeltaS;
		AverageSpeedElapsedS += DeltaS;
	}
}

void UDeliveryOrder::ResetSpeedRecord()
{
	SpeedRecordMs = 0.f;
	AverageSpeedDistanceM = 0.0;
	AverageSpeedElapsedS = 0.0;
}

ECargoRuleResult UDeliveryOrder::GetRuleResult() const
{
	if (!Rule)
	{
		return ECargoRuleResult::NoRule;
	}
	return Rule->HasFailed() ? ECargoRuleResult::Failed : ECargoRuleResult::Achieved;
}

bool UDeliveryOrder::TryPickUp()
{
	if (State != EOrderState::Offered)
	{
		return false;
	}
	State = EOrderState::Carrying;
	ResetSpeedRecord();
	// Before the pickup is published: its subscribers read the rule, in no fixed order.
	if (Rule)
	{
		Rule->Begin();
	}
	return true;
}

bool UDeliveryOrder::TryReturnToOffered()
{
	if (State != EOrderState::Carrying || AreAllDestinationsServed())
	{
		return false;
	}
	State = EOrderState::Offered;
	ActiveShotId = 0;
	ResetSpeedRecord();
	return true;
}

bool UDeliveryOrder::TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place)
{
	return TryMarkDestinationServed(Method, Place, 0);
}

bool UDeliveryOrder::TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place, uint64 ShotId)
{
	if (State != EOrderState::Carrying || ShotId != ActiveShotId || Method == EDestinationKind::ShipArrivalOrGateShot
		|| (ShotId != 0 && Method != EDestinationKind::GateShot))
	{
		return false;
	}
	const int32 Index = FindUnservedDestinationIndex(Method, Place);
	if (Index == INDEX_NONE || (Method == EDestinationKind::GateShot && ShotId == 0
		&& Destinations[Index].Kind == EDestinationKind::ShipArrivalOrGateShot))
	{
		return false;
	}
	Destinations[Index].bServed = true;
	ActiveShotId = 0;
	return true;
}

bool UDeliveryOrder::TryComplete()
{
	if (State != EOrderState::Carrying || !AreAllDestinationsServed())
	{
		return false;
	}
	State = EOrderState::Completed;
	ResetSpeedRecord();
	return true;
}

bool UDeliveryOrder::HasUnservedDestination(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const
{
	return FindUnservedDestinationIndex(Kind, Place) != INDEX_NONE;
}

bool UDeliveryOrder::AreAllDestinationsServed() const
{
	return !Destinations.ContainsByPredicate([](const FDeliveryDestination& Destination) { return !Destination.bServed; });
}

const FDeliveryDestination* UDeliveryOrder::FindUnservedDestination(EDestinationKind Kind) const
{
	return Destinations.FindByPredicate([Kind](const FDeliveryDestination& Destination)
	{
		return !Destination.bServed && Destination.SupportsDeliveryMethod(Kind);
	});
}

int32 UDeliveryOrder::FindUnservedDestinationIndex(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const
{
	return Destinations.IndexOfByPredicate([Kind, &Place](const FDeliveryDestination& Destination)
	{
		return !Destination.bServed && Destination.SupportsDeliveryMethod(Kind) && Destination.Place == Place;
	});
}
