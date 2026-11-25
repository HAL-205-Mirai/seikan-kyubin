#include "Delivery/Round/OrderDirectorComponent.h"

#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "EngineUtils.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrderDirector, Log, All);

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

bool UOrderDirectorComponent::TryOfferOrder()
{
	const UGameRoundClockComponent* RoundClock = GetOwner()->FindComponentByClass<UGameRoundClockComponent>();
	if (RoundClock && RoundClock->IsIntroPlaying())
	{
		return false;
	}
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	if (!Board || !Board->GetOrders().IsEmpty())
	{
		return false;
	}
	if (!Config)
	{
		WarnOnce(EOfferBlock::NoConfig, 0);
		return false;
	}
	const TArray<int32> StrategyOrder = PickStrategyOrder();
	if (StrategyOrder.IsEmpty())
	{
		WarnOnce(EOfferBlock::NoStrategy, 0);
		return false;
	}
	if (Config->AllowedSystems.IsEmpty())
	{
		WarnOnce(EOfferBlock::NoAllowedSystems, 0);
		return false;
	}

	const FOrderCandidates Candidates = CollectCandidates();
	for (const int32 Index : StrategyOrder)
	{
		const UOrderStrategy& Strategy = *Config->Strategies[Index].Strategy;
		if (const TOptional<FOrderDraft> Draft = Strategy.MakeOrder(Candidates, Stream))
		{
			WarnedBlock = EOfferBlock::None;
			bOfferedAnyOrder = true;
			Board->Add(Draft->CargoType, Draft->PickupPlace, Draft->Destination);
			return true;
		}
		if (!Candidates.bHasShootingGate && Strategy.IsA<UGateShotStrategy>())
		{
			WarnNoShootingGateOnce(Strategy);
		}
	}
	WarnOnce(EOfferBlock::NoDraft, Candidates.All.Num());
	return false;
}

FOrderCandidates UOrderDirectorComponent::CollectCandidates() const
{
	FOrderCandidates Candidates;
	if (!Config)
	{
		return Candidates;
	}
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		const UStellarSystemDefinition* Definition = It->Definition;
		if (!Definition)
		{
			continue;
		}
		const bool bAllowed = Config->AllowedSystems.Contains(Definition);
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : It->GetPlanets())
		{
			if (!IsValid(Entry.Value) || !Entry.Value->CanCapture())
			{
				continue;
			}
			const FDeliveryPlaceRef Place{ Definition->GetFName(), Entry.Value->PlanetId };
			Candidates.All.Add(Place);
			if (bAllowed)
			{
				Candidates.Allowed.Add(Place);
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
	TryOfferOrder();
}

TArray<int32> UOrderDirectorComponent::PickStrategyOrder()
{
	const TArray<FWeightedOrderStrategy>& Strategies = Config->Strategies;
	TArray<int32> Picked;
	const int32 FirstIndex = Config->FirstOrderStrategyIndex;
	if (!bOfferedAnyOrder && Strategies.IsValidIndex(FirstIndex) && Strategies[FirstIndex].Strategy)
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

void UOrderDirectorComponent::WarnOnce(EOfferBlock Block, int32 CandidateCount)
{
	if (Block == WarnedBlock)
	{
		return;
	}
	WarnedBlock = Block;
	switch (Block)
	{
	case EOfferBlock::NoConfig:
		UE_LOG(LogOrderDirector, Warning, TEXT("%s has no Config; no order is offered"), *GetPathName());
		break;
	case EOfferBlock::NoStrategy:
		UE_LOG(LogOrderDirector, Warning, TEXT("Config '%s' has no entry in Strategies with a strategy and a weight above 0; no order is offered"),
			*Config->GetName());
		break;
	case EOfferBlock::NoAllowedSystems:
		UE_LOG(LogOrderDirector, Warning, TEXT("Config '%s' allows no system; no order is offered"), *Config->GetName());
		break;
	case EOfferBlock::NoDraft:
		UE_LOG(LogOrderDirector, Warning, TEXT("No strategy of '%s' made an order from %d capturable planets in this world"),
			*Config->GetName(), CandidateCount);
		break;
	case EOfferBlock::None:
		break;
	}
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
