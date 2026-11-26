#include "Delivery/Round/OrderDirectorComponent.h"

#include "Algo/Count.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "EngineUtils.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrderDirector, Log, All);

namespace OrderDirectorPrivate
{
	bool IsAnyOrderCarried(const UOrderBoardComponent& Board)
	{
		return Board.GetOrders().ContainsByPredicate([](const UDeliveryOrder* Order)
		{
			return Order->GetState() == EOrderState::Carrying;
		});
	}

	int32 CountOfferedPickupsIn(const UOrderBoardComponent& Board, FName SystemId)
	{
		return Algo::CountIf(Board.GetOrders(), [SystemId](const UDeliveryOrder* Order)
		{
			return Order->GetState() == EOrderState::Offered && Order->GetPickupPlace().SystemId == SystemId;
		});
	}
}

UOrderDirectorComponent::UOrderDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UOrderDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	Stream.GenerateNewSeed();
}

int32 UOrderDirectorComponent::TryOfferOrders()
{
	using namespace OrderDirectorPrivate;

	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return 0;
	}
	const UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	if (!Board || IsAnyOrderCarried(*Board))
	{
		return 0;
	}
	if (!Config || Config->Systems.IsEmpty())
	{
		WarnNoSystemsOnce();
		return 0;
	}

	int32 AddedCount = 0;
	for (const FSystemOrderSettings& Settings : Config->Systems)
	{
		if (!Settings.System)
		{
			continue;
		}
		int32 OfferedCount = CountOfferedPickupsIn(*Board, Settings.System->GetFName());
		while (OfferedCount < Settings.MinOfferedOrders && TryOfferOrderIn(Settings))
		{
			++OfferedCount;
			++AddedCount;
		}
	}
	return AddedCount;
}

bool UOrderDirectorComponent::TryOfferOrderIn(const FSystemOrderSettings& Settings)
{
	const FOrderCandidates Candidates = CollectCandidates(*Settings.System);
	for (const int32 Index : PickStrategyOrder(Settings))
	{
		const UOrderStrategy& Strategy = *Settings.Strategies[Index].Strategy;
		if (const TOptional<FOrderDraft> Draft = Strategy.MakeOrder(Candidates, Stream))
		{
			SystemsWarnedNoDraft.Remove(Candidates.PickupSystemId);
			bOfferedFirstOrder |= Settings.System == Config->FirstOrderSystem;
			GetOwner()->FindComponentByClass<UOrderBoardComponent>()->Add(Draft->CargoType, Draft->PickupPlace, Draft->Destination);
			return true;
		}
		if (!Candidates.bHasShootingGate && Strategy.IsA<UGateShotStrategy>())
		{
			WarnNoShootingGateOnce(Strategy);
		}
	}
	WarnNoDraftOnce(*Settings.System, Candidates.Pickups.Num());
	return false;
}

FOrderCandidates UOrderDirectorComponent::CollectCandidates(const UStellarSystemDefinition& PickupSystem) const
{
	FOrderCandidates Candidates;
	Candidates.PickupSystemId = PickupSystem.GetFName();
	const UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	const auto IsOfferedPickup = [Board](const FDeliveryPlaceRef& Place)
	{
		return Board && Board->GetOrders().ContainsByPredicate([&Place](const UDeliveryOrder* Order)
		{
			return Order->GetState() == EOrderState::Offered && Order->GetPickupPlace() == Place;
		});
	};
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		const UStellarSystemDefinition* Definition = It->Definition;
		if (!Definition)
		{
			continue;
		}
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : It->GetPlanets())
		{
			if (!IsValid(Entry.Value) || !Entry.Value->CanCapture())
			{
				continue;
			}
			const FDeliveryPlaceRef Place{ Definition->GetFName(), Entry.Value->PlanetId };
			Candidates.All.Add(Place);
			if (Definition == &PickupSystem && !IsOfferedPickup(Place))
			{
				Candidates.Pickups.Add(Place);
			}
		}
	}
	const UDeliveryRouterComponent* Router = GetOwner()->FindComponentByClass<UDeliveryRouterComponent>();
	Candidates.bHasShootingGate = Router && Router->HasShootingGate();
	return Candidates;
}

void UOrderDirectorComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TryOfferOrders();
}

TArray<int32> UOrderDirectorComponent::PickStrategyOrder(const FSystemOrderSettings& Settings) const
{
	const TArray<FWeightedOrderStrategy>& Strategies = Settings.Strategies;
	TArray<int32> Picked;
	const int32 FirstIndex = Config->FirstOrderStrategyIndex;
	if (!bOfferedFirstOrder && Settings.System == Config->FirstOrderSystem && Strategies.IsValidIndex(FirstIndex)
		&& Strategies[FirstIndex].Strategy)
	{
		Picked.Add(FirstIndex);
	}

	TArray<int32> Remaining;
	for (int32 Index = 0; Index < Strategies.Num(); ++Index)
	{
		if (Strategies[Index].Strategy && Strategies[Index].Weight > 0.f && !Picked.Contains(Index))
		{
			Remaining.Add(Index);
		}
	}
	// A weighted draw without replacement: the picked entry first, the others as the fallbacks in drawn order.
	while (!Remaining.IsEmpty())
	{
		float TotalWeight = 0.f;
		for (const int32 Index : Remaining)
		{
			TotalWeight += Strategies[Index].Weight;
		}
		float Roll = Stream.FRand() * TotalWeight;
		int32 Drawn = Remaining.Num() - 1;
		for (int32 Slot = 0; Slot < Remaining.Num(); ++Slot)
		{
			Roll -= Strategies[Remaining[Slot]].Weight;
			if (Roll < 0.f)
			{
				Drawn = Slot;
				break;
			}
		}
		Picked.Add(Remaining[Drawn]);
		Remaining.RemoveAt(Drawn);
	}
	return Picked;
}

void UOrderDirectorComponent::WarnNoSystemsOnce()
{
	if (bWarnedNoSystems)
	{
		return;
	}
	bWarnedNoSystems = true;
	UE_LOG(LogOrderDirector, Warning, TEXT("%s has no Config or its Config has no system; no order is offered"), *GetPathName());
}

void UOrderDirectorComponent::WarnNoDraftOnce(const UStellarSystemDefinition& System, int32 PickupCount)
{
	bool bAlreadyWarned = false;
	SystemsWarnedNoDraft.Add(System.GetFName(), &bAlreadyWarned);
	if (bAlreadyWarned)
	{
		return;
	}
	UE_LOG(LogOrderDirector, Warning, TEXT("No strategy of '%s' for %s made an order from %d free pickup planets"),
		*Config->GetName(), *System.GetName(), PickupCount);
}

void UOrderDirectorComponent::WarnNoShootingGateOnce(const UOrderStrategy& Strategy)
{
	if (bWarnedNoShootingGate)
	{
		return;
	}
	bWarnedNoShootingGate = true;
	UE_LOG(LogOrderDirector, Warning, TEXT("Strategy %s of '%s' is skipped: this world has no shooting gate"),
		*Strategy.GetName(), *Config->GetName());
}
