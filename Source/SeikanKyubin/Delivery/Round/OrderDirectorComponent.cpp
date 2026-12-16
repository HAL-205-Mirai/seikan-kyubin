#include "Delivery/Round/OrderDirectorComponent.h"

#include "Algo/Count.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrderDirector, Log, All);

namespace OrderDirectorPrivate
{
	/** One objective's drawable entries of one cargo. */
	struct FObjectiveGroup
	{
		const UCargoTypeDefinition* CargoType = nullptr;
		EOrderObjective Objective = EOrderObjective::None;
		TArray<int32> Entries;
	};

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

	/**
	 * Candidates whose order neither waits where the ship delivers nor delivers where another order waits: an arriving
	 * ship would pick that order up at once.
	 */
	FOrderCandidates WithoutBusyPlaces(FOrderCandidates Candidates, const UOrderBoardComponent& Board)
	{
		Candidates.Pickups.RemoveAll([&Board](const FDeliveryPlaceRef& Place)
		{
			return Board.GetLastDeliveryPlace() == Place
				|| Board.GetOrders().ContainsByPredicate([&Place](const UDeliveryOrder* Order)
				{
					return Order->GetDestinations().ContainsByPredicate([&Place](const FDeliveryDestination& Destination)
					{
						return Destination.Place == Place;
					});
				});
		});
		Candidates.All.RemoveAll([&Board](const FDeliveryPlaceRef& Place)
		{
			return Board.GetOrders().ContainsByPredicate([&Place](const UDeliveryOrder* Order)
			{
				return Order->GetPickupPlace() == Place;
			});
		});
		return Candidates;
	}

	/** True when some free pickup has a target in its own system, or outside it. */
	bool CanReachTarget(const FOrderCandidates& Candidates, bool bSameSystem)
	{
		for (const FDeliveryPlaceRef& Pickup : Candidates.Pickups)
		{
			for (const FDeliveryPlaceRef& Place : Candidates.All)
			{
				if (Place != Pickup && (Place.SystemId == Pickup.SystemId) == bSameSystem)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** The reach a strategy's own system scope needs. */
	bool CanReachScope(const UOrderStrategy& Strategy, bool bSameSystemReach, bool bOtherSystemReach)
	{
		if (Strategy.IsA<UGateShotStrategy>())
		{
			return bOtherSystemReach;
		}
		if (const URandomPlanetPairStrategy* Pair = Cast<URandomPlanetPairStrategy>(&Strategy))
		{
			return Pair->Scope == EPlanetPairScope::SameSystem ? bSameSystemReach : bOtherSystemReach;
		}
		// A route this code does not know stays in the draw; its MakeOrder decides.
		return bSameSystemReach || bOtherSystemReach;
	}

	FObjectiveGroup& FindOrAddGroup(TArray<FObjectiveGroup>& Groups, const UCargoTypeDefinition* CargoType,
		EOrderObjective Objective)
	{
		for (FObjectiveGroup& Group : Groups)
		{
			if (Group.CargoType == CargoType && Group.Objective == Objective)
			{
				return Group;
			}
		}
		FObjectiveGroup& Added = Groups.AddDefaulted_GetRef();
		Added.CargoType = CargoType;
		Added.Objective = Objective;
		return Added;
	}

	/** One draw: a cargo, one of its objectives, one of that objective's entries by weight. Spends the entry. */
	bool PickOne(TArray<FObjectiveGroup>& Groups, const FSystemOrderSettings& Settings, const FRandomStream& Stream,
		FOrderChoice& OutChoice)
	{
		TArray<const UCargoTypeDefinition*> Cargos;
		for (const FObjectiveGroup& Group : Groups)
		{
			Cargos.AddUnique(Group.CargoType);
		}
		if (Cargos.IsEmpty())
		{
			return false;
		}
		const UCargoTypeDefinition* Cargo = Cargos[Stream.RandHelper(Cargos.Num())];


		TArray<int32> ObjectiveSlots;
		for (int32 Slot = 0; Slot < Groups.Num(); ++Slot)
		{
			if (Groups[Slot].CargoType == Cargo)
			{
				ObjectiveSlots.Add(Slot);
			}
		}
		const int32 Slot = ObjectiveSlots[Stream.RandHelper(ObjectiveSlots.Num())];
		FObjectiveGroup& Group = Groups[Slot];

		float TotalWeight = 0.f;
		for (const int32 Entry : Group.Entries)
		{
			TotalWeight += Settings.Strategies[Entry].Weight;
		}
		float Roll = Stream.FRand() * TotalWeight;
		int32 Drawn = Group.Entries.Last();
		for (const int32 Entry : Group.Entries)
		{
			Roll -= Settings.Strategies[Entry].Weight;
			if (Roll < 0.f)
			{
				Drawn = Entry;
				break;
			}
		}
		OutChoice = { Drawn, Group.Objective };

		Group.Entries.Remove(Drawn);
		if (Group.Entries.IsEmpty())
		{
			Groups.RemoveAt(Slot);
		}
		return true;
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
	if (USKKBProgressionComponent* Progression = GetOwner()->FindComponentByClass<USKKBProgressionComponent>())
	{
		Progression->OnCargoUnlocked.AddUObject(this, &UOrderDirectorComponent::HandleCargoUnlocked);
		Progression->OnProgressionChanged.AddUObject(this, &UOrderDirectorComponent::HandleProgressionChanged);
	}
}

bool UOrderDirectorComponent::IsCargoOffered(const UCargoTypeDefinition* Cargo) const
{
	const USKKBProgressionComponent* Progression = GetOwner()->FindComponentByClass<USKKBProgressionComponent>();
	return !Progression || Progression->IsUnlocked(Cargo);
}

void UOrderDirectorComponent::HandleCargoUnlocked(const UCargoTypeDefinition& Cargo)
{
	const APawn* Ship = UGameplayStatics::GetPlayerPawn(this, 0);
	ReplaceNearestOffer(Cargo, Ship ? Ship->GetActorLocation() : FVector::ZeroVector);
}

void UOrderDirectorComponent::HandleProgressionChanged()
{
	// A round reset locks the cargo again before its first order came.
	if (ForcedCargo && !IsCargoOffered(ForcedCargo))
	{
		ForcedCargo = nullptr;
	}
}

bool UOrderDirectorComponent::ReplaceNearestOffer(const UCargoTypeDefinition& Cargo, const FVector& ShipLocation)
{
	ForcedCargo = &Cargo;
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	if (!Board || !Config || !UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	const auto HasCargo = [&Cargo](const FWeightedOrderStrategy& Entry)
	{
		return Entry.Strategy && Entry.Weight > 0.f && Entry.Strategy->CargoType == &Cargo;
	};
	const UDeliveryOrder* Nearest = nullptr;
	const FSystemOrderSettings* NearestSettings = nullptr;
	double NearestDistanceSquared = TNumericLimits<double>::Max();
	for (const UDeliveryOrder* Order : Board->GetOrders())
	{
		if (Order->GetState() != EOrderState::Offered)
		{
			continue;
		}
		const FDeliveryPlaceRef& Pickup = Order->GetPickupPlace();
		const FSystemOrderSettings* Settings = Config->Systems.FindByPredicate([&Pickup, &HasCargo](const FSystemOrderSettings& Candidate)
		{
			return Candidate.System && Candidate.System->GetFName() == Pickup.SystemId && Candidate.Strategies.ContainsByPredicate(HasCargo);
		});
		const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(GetWorld(), Pickup.SystemId, Pickup.PlanetId);
		if (!Settings || !Planet)
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared(Planet->GetActorLocation(), ShipLocation);
		if (DistanceSquared < NearestDistanceSquared)
		{
			Nearest = Order;
			NearestSettings = Settings;
			NearestDistanceSquared = DistanceSquared;
		}
	}
	if (!Nearest)
	{
		return false;
	}
	Board->Withdraw(Nearest->GetId());
	return TryOfferOrderIn(*Board, *NearestSettings);
}

bool UOrderDirectorComponent::AddOrderOfCargo(const UCargoTypeDefinition& Cargo, FOrderId& OutOrderId)
{
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	if (!Board || !Config || !UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return false;
	}
	const auto MatchesCargo = [&Cargo](const FWeightedOrderStrategy& Entry)
	{
		return Entry.Strategy && Entry.Weight > 0.f && Entry.Strategy->CargoType == &Cargo;
	};
	for (const FSystemOrderSettings& Settings : Config->Systems)
	{
		if (!Settings.System || !Settings.Strategies.ContainsByPredicate(MatchesCargo))
		{
			continue;
		}
		const FOrderCandidates Candidates = CollectCandidates(*Board, *Settings.System);
		const FOrderCandidates QuietCandidates = OrderDirectorPrivate::WithoutBusyPlaces(Candidates, *Board);
		for (const FWeightedOrderStrategy& Entry : Settings.Strategies)
		{
			if (!MatchesCargo(Entry))
			{
				continue;
			}
			TOptional<FOrderDraft> Draft = Entry.Strategy->MakeOrder(QuietCandidates, Stream, EOrderRoute::Ship);
			if (!Draft)
			{
				Draft = Entry.Strategy->MakeOrder(Candidates, Stream, EOrderRoute::Ship);
			}
			if (!Draft)
			{
				continue;
			}
			Draft->Objective = EOrderObjective::None;
			Draft->TargetSpeedMs = 0.f;
			OutOrderId = Board->Add(Draft->CargoType, Draft->PickupPlace, Draft->Destination,
				Draft->Objective, Draft->TargetSpeedMs);
			return true;
		}
	}
	return false;
}

int32 UOrderDirectorComponent::TryOfferOrders()
{
	using namespace OrderDirectorPrivate;

	if (!UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
	{
		return 0;
	}
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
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
		while (OfferedCount < Settings.MinOfferedOrders && TryOfferOrderIn(*Board, Settings))
		{
			++OfferedCount;
			++AddedCount;
		}
	}
	return AddedCount;
}

bool UOrderDirectorComponent::TryOfferOrderIn(UOrderBoardComponent& Board, const FSystemOrderSettings& Settings)
{
	const FOrderCandidates Candidates = CollectCandidates(Board, *Settings.System);
	if (TryOfferOrderFrom(OrderDirectorPrivate::WithoutBusyPlaces(Candidates, Board), Board, Settings)
		|| TryOfferOrderFrom(Candidates, Board, Settings))
	{
		return true;
	}
	WarnNoDraftOnce(*Settings.System, Candidates.Pickups.Num());
	return false;
}

bool UOrderDirectorComponent::TryOfferOrderFrom(const FOrderCandidates& Candidates, UOrderBoardComponent& Board,
	const FSystemOrderSettings& Settings)
{
	for (const FOrderChoice& Choice : PickOrderChoices(Candidates, Settings))
	{
		const UOrderStrategy& Strategy = *Settings.Strategies[Choice.EntryIndex].Strategy;
		// Only a Shooting Gate objective asks the route for the gate.
		TOptional<FOrderDraft> Draft = Strategy.MakeOrder(Candidates, Stream,
			Choice.Objective == EOrderObjective::ShootingGate ? EOrderRoute::ShipOrGate : EOrderRoute::Ship);
		if (!Draft)
		{
			continue;
		}
		Draft->Objective = Choice.Objective;
		switch (Choice.Objective)
		{
		case EOrderObjective::MaxSpeed:
			Draft->TargetSpeedMs = Config->TargetSpeedMs;
			break;
		case EOrderObjective::AverageSpeed:
			Draft->TargetSpeedMs = Config->TargetAverageSpeedMs;
			break;
		default:
			break;
		}
		SystemsWarnedNoDraft.Remove(Candidates.PickupSystemId);
		bOfferedFirstOrder |= Settings.System == Config->FirstOrderSystem;
		if (Draft->CargoType == ForcedCargo)
		{
			ForcedCargo = nullptr;
		}
		Board.Add(Draft->CargoType, Draft->PickupPlace, Draft->Destination, Draft->Objective, Draft->TargetSpeedMs);
		return true;
	}
	return false;
}

FOrderCandidates UOrderDirectorComponent::CollectCandidates(const UOrderBoardComponent& Board,
	const UStellarSystemDefinition& PickupSystem) const
{
	FOrderCandidates Candidates;
	Candidates.PickupSystemId = PickupSystem.GetFName();
	const auto IsOfferedPickup = [&Board](const FDeliveryPlaceRef& Place)
	{
		return Board.GetOrders().ContainsByPredicate([&Place](const UDeliveryOrder* Order)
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

TArray<FOrderChoice> UOrderDirectorComponent::PickOrderChoices(const FOrderCandidates& Candidates,
	const FSystemOrderSettings& Settings) const
{
	using namespace OrderDirectorPrivate;

	TArray<FOrderChoice> Choices;
	if (!Config || Candidates.Pickups.IsEmpty())
	{
		return Choices;
	}
	const auto IsObjectiveOn = [this](EOrderObjective Objective)
	{
		switch (Objective)
		{
		case EOrderObjective::None:
			return Config->NormalWeight > 0.f;
		case EOrderObjective::MaxSpeed:
			return Config->MaxSpeedWeight > 0.f;
		case EOrderObjective::AverageSpeed:
			return Config->AverageSpeedWeight > 0.f;
		case EOrderObjective::ShootingGate:
			return Config->ShootingGateWeight > 0.f;
		default:
			return false;
		}
	};

	// The cargo and objective groups every enabled mode can serve; an entry of weight 0 is never in them.
	const bool bSameSystemReach = CanReachTarget(Candidates, true);
	const bool bOtherSystemReach = CanReachTarget(Candidates, false);
	TArray<FObjectiveGroup> Groups;
	for (int32 Index = 0; Index < Settings.Strategies.Num(); ++Index)
	{
		const FWeightedOrderStrategy& Entry = Settings.Strategies[Index];
		if (!Entry.Strategy || Entry.Weight <= 0.f || !IsCargoOffered(Entry.Strategy->CargoType)
			|| !CanReachScope(*Entry.Strategy, bSameSystemReach, bOtherSystemReach))
		{
			continue;
		}
		// Only a gate strategy makes a Shooting Gate order; every other route is an ordinary ship route.
		const bool bGate = Entry.Strategy->IsA<UGateShotStrategy>();
		if (!bGate && IsObjectiveOn(EOrderObjective::None))
		{
			FindOrAddGroup(Groups, Entry.Strategy->CargoType, EOrderObjective::None).Entries.Add(Index);
		}
		if (IsObjectiveOn(EOrderObjective::MaxSpeed))
		{
			FindOrAddGroup(Groups, Entry.Strategy->CargoType, EOrderObjective::MaxSpeed).Entries.Add(Index);
		}
		if (IsObjectiveOn(EOrderObjective::AverageSpeed))
		{
			FindOrAddGroup(Groups, Entry.Strategy->CargoType, EOrderObjective::AverageSpeed).Entries.Add(Index);
		}
		if (bGate && IsObjectiveOn(EOrderObjective::ShootingGate) && Candidates.bHasShootingGate)
		{
			FindOrAddGroup(Groups, Entry.Strategy->CargoType, EOrderObjective::ShootingGate).Entries.Add(Index);
		}
	}

	// The temporary debug order takes its entry first whatever the draw; -1 is off.
	const int32 FirstIndex = Config->FirstOrderStrategyIndex;
	if (!bOfferedFirstOrder && Settings.System == Config->FirstOrderSystem
		&& Settings.Strategies.IsValidIndex(FirstIndex) && Settings.Strategies[FirstIndex].Strategy
		&& IsCargoOffered(Settings.Strategies[FirstIndex].Strategy->CargoType))
	{
		const UOrderStrategy& First = *Settings.Strategies[FirstIndex].Strategy;
		Choices.Add({ FirstIndex, First.IsA<UGateShotStrategy>() ? EOrderObjective::ShootingGate : EOrderObjective::None });
		for (FObjectiveGroup& Group : Groups)
		{
			Group.Entries.Remove(FirstIndex);
		}
		Groups.RemoveAll([](const FObjectiveGroup& Group) { return Group.Entries.IsEmpty(); });
	}

	// A just-unlocked cargo's entries come before every other cargo's, so its first order is the next one made.
	TArray<FObjectiveGroup> ForcedGroups;
	if (ForcedCargo)
	{
		ForcedGroups = Groups.FilterByPredicate([this](const FObjectiveGroup& Group) { return Group.CargoType == ForcedCargo; });
		Groups.RemoveAll([this](const FObjectiveGroup& Group) { return Group.CargoType == ForcedCargo; });
	}
	FOrderChoice Choice;
	while (PickOne(ForcedGroups, Settings, Stream, Choice) || PickOne(Groups, Settings, Stream, Choice))
	{
		Choices.Add(Choice);
	}
	return Choices;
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
