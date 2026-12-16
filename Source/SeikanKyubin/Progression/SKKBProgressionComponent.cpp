#include "Progression/SKKBProgressionComponent.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/StellarSystemActor.h"

namespace ProgressionDebug
{
	FString UpgradeName(const EShipUpgrade Upgrade)
	{
		return StaticEnum<EShipUpgrade>()->GetNameStringByValue(static_cast<int64>(Upgrade));
	}

	// ponytail: the asset name, because the debug font has no glyphs for the Japanese display names.
	FString CargoName(const UCargoTypeDefinition& Cargo)
	{
		FString Name = Cargo.GetName();
		Name.RemoveFromStart(TEXT("DA_CargoType_"));
		return Name;
	}

	FString RewardLabel(const FPlanetReward& Reward)
	{
		switch (Reward.Content)
		{
		case EPlanetRewardContent::Upgrade: return UpgradeName(Reward.Upgrade);
		case EPlanetRewardContent::Unlock: return CargoName(*Reward.Cargo);
		default: return TEXT("-");
		}
	}

	FString StatusLine(const USKKBProgressionComponent& Progression)
	{
		FString Line;
		for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
		{
			const EShipUpgrade Upgrade = static_cast<EShipUpgrade>(Index);
			Line += FString::Printf(TEXT("%s %d  "), *UpgradeName(Upgrade), Progression.GetLevel(Upgrade));
		}
		const FString Cargos = FString::JoinBy(Progression.GetUnlockedCargos(), TEXT(", "),
			[](const UCargoTypeDefinition* Cargo) { return CargoName(*Cargo); });
		return Line + TEXT("|  ") + (Cargos.IsEmpty() ? TEXT("-") : *Cargos);
	}
}

USKKBProgressionComponent* USKKBProgressionComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->FindComponentByClass<USKKBProgressionComponent>() : nullptr;
}

void USKKBProgressionComponent::BeginPlay()
{
	Super::BeginPlay();
	Stream.GenerateNewSeed();
	if (UCargoReceiverSubsystem* Receivers = GetWorld()->GetSubsystem<UCargoReceiverSubsystem>())
	{
		SatisfiedHandle = Receivers->OnAnyReceiverSatisfied.AddUObject(this, &USKKBProgressionComponent::HandleReceiverSatisfied);
	}
	Reset();
}

void USKKBProgressionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		Receivers->OnAnyReceiverSatisfied.Remove(SatisfiedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void USKKBProgressionComponent::Reset()
{
	for (int32& Level : Levels)
	{
		Level = 0;
	}
	UnlockedCargos.Reset();
	DealRewards();
	OnProgressionChanged.Broadcast();
}

FPlanetReward USKKBProgressionComponent::GetPlanetReward(const APlanet* Planet) const
{
	const FPlanetRewardRecord* Record = PlanetRewards.Find(Planet);
	return Record ? Record->Reward : FPlanetReward();
}

float USKKBProgressionComponent::GetUpgradeValue(const EShipUpgrade Upgrade, const float Level0Value) const
{
	return Upgrades ? Upgrades->GetValue(Upgrade, GetLevel(Upgrade), Level0Value) : Level0Value;
}

int32 USKKBProgressionComponent::GetCargoCapacity(const int32 Level0Capacity) const
{
	return Upgrades ? Upgrades->GetCargoCapacity(GetLevel(EShipUpgrade::PickupRange), Level0Capacity) : Level0Capacity;
}

bool USKKBProgressionComponent::IsUnlocked(const UCargoTypeDefinition* Cargo) const
{
	return Cargo && (Cargo->bUnlockedAtStart || UnlockedCargos.Contains(Cargo));
}

TArray<const UCargoTypeDefinition*> USKKBProgressionComponent::CollectLockableCargos() const
{
	TArray<const UCargoTypeDefinition*> Lockable;
	const UOrderDirectorComponent* Director = GetOwner()->FindComponentByClass<UOrderDirectorComponent>();
	const UOrderDirectorConfig* Config = Director ? Director->GetConfig() : nullptr;
	if (!Config)
	{
		return Lockable;
	}
	for (const FSystemOrderSettings& Settings : Config->Systems)
	{
		for (const FWeightedOrderStrategy& Entry : Settings.Strategies)
		{
			const UCargoTypeDefinition* Cargo = Entry.Strategy ? Entry.Strategy->CargoType.Get() : nullptr;
			if (Cargo && !Cargo->bUnlockedAtStart)
			{
				Lockable.AddUnique(Cargo);
			}
		}
	}
	return Lockable;
}

void USKKBProgressionComponent::DealRewards()
{
	PlanetRewards.Reset();

	TArray<const AStellarSystemActor*> Systems;
	for (TActorIterator<AStellarSystemActor> System(GetWorld()); System; ++System)
	{
		if (System->PlanetAttributes)
		{
			Systems.Add(*System);
		}
	}
	// A fixed order, so one seed deals one result.
	Systems.Sort([](const AStellarSystemActor& Left, const AStellarSystemActor& Right) { return Left.GetName() < Right.GetName(); });

	for (int32 SystemIndex = 0; SystemIndex < Systems.Num(); ++SystemIndex)
	{
		for (const FPlanetAttributes& Row : Systems[SystemIndex]->PlanetAttributes->Planets)
		{
			if (const APlanet* Planet = Systems[SystemIndex]->FindPlanet(Row.PlanetId))
			{
				FPlanetRewardRecord Record{ FPlanetReward(), Row.RewardType, SystemIndex };
				AssignReward(Record);
				PlanetRewards.Add(Planet, Record);
			}
		}
	}
}

static bool IsSatisfied(const APlanet& Planet)
{
	const UCargoReceiverComponent* Receiver = Planet.GetCargoReceiver();
	return Receiver->Satisfaction >= Receiver->SatisfactionTarget;
}

void USKKBProgressionComponent::ReassignUsedUpRewards()
{
	for (TPair<TWeakObjectPtr<const APlanet>, FPlanetRewardRecord>& Entry : PlanetRewards)
	{
		const APlanet* Planet = Entry.Key.Get();
		if (Planet && !IsSatisfied(*Planet) && IsUsedUp(Entry.Value.Reward))
		{
			AssignReward(Entry.Value);
		}
	}
}

void USKKBProgressionComponent::AssignReward(FPlanetRewardRecord& Record)
{
	const bool bPrefersUnlock = Record.PreferredKind == EPlanetRewardType::Unlock;
	TArray<FPlanetReward> Candidates = CollectAvailableRewards(Record.PreferredKind);
	if (Candidates.IsEmpty())
	{
		Candidates = CollectAvailableRewards(bPrefersUnlock ? EPlanetRewardType::Upgrade : EPlanetRewardType::Unlock);
	}

	TArray<FPlanetReward> LeastShown;
	TPair<int32, int32> FewestPlanets(MAX_int32, MAX_int32);
	for (const FPlanetReward& Candidate : Candidates)
	{
		const TPair<int32, int32> Planets = CountPlanetsShowing(Candidate, Record.SystemIndex);
		if (Planets < FewestPlanets)
		{
			FewestPlanets = Planets;
			LeastShown.Reset();
		}
		if (Planets == FewestPlanets)
		{
			LeastShown.Add(Candidate);
		}
	}
	Record.Reward = LeastShown.IsEmpty() ? FPlanetReward() : LeastShown[Stream.RandRange(0, LeastShown.Num() - 1)];
}

bool USKKBProgressionComponent::IsUsedUp(const FPlanetReward& Reward) const
{
	switch (Reward.Content)
	{
	case EPlanetRewardContent::Upgrade: return GetLevel(Reward.Upgrade) >= ShipUpgrade::MaxLevel;
	case EPlanetRewardContent::Unlock: return IsUnlocked(Reward.Cargo);
	default: return false;
	}
}

TArray<FPlanetReward> USKKBProgressionComponent::CollectAvailableRewards(const EPlanetRewardType Kind) const
{
	TArray<FPlanetReward> Rewards;
	if (Kind == EPlanetRewardType::Upgrade)
	{
		for (int32 Upgrade = 0; Upgrade < ShipUpgrade::Count; ++Upgrade)
		{
			Rewards.Add({ EPlanetRewardContent::Upgrade, static_cast<EShipUpgrade>(Upgrade), nullptr });
		}
	}
	else
	{
		for (const UCargoTypeDefinition* Cargo : CollectLockableCargos())
		{
			Rewards.Add({ EPlanetRewardContent::Unlock, EShipUpgrade::PickupRange, Cargo });
		}
	}
	Rewards.RemoveAll([this](const FPlanetReward& Reward) { return IsUsedUp(Reward); });
	return Rewards;
}

TPair<int32, int32> USKKBProgressionComponent::CountPlanetsShowing(const FPlanetReward& Reward, const int32 SystemIndex) const
{
	TPair<int32, int32> Planets(0, 0);
	for (const TPair<TWeakObjectPtr<const APlanet>, FPlanetRewardRecord>& Entry : PlanetRewards)
	{
		const FPlanetReward& Shown = Entry.Value.Reward;
		const APlanet* Planet = Entry.Key.Get();
		if (Planet && !IsSatisfied(*Planet) && Shown == Reward)
		{
			Planets.Key += Entry.Value.SystemIndex == SystemIndex;
			++Planets.Value;
		}
	}
	return Planets;
}

void USKKBProgressionComponent::HandleReceiverSatisfied(const UCargoReceiverComponent& Receiver)
{
	const FPlanetReward Reward = GetPlanetReward(Cast<APlanet>(Receiver.GetOwner()));
	if (Reward.Content == EPlanetRewardContent::Upgrade)
	{
		RaiseLevel(Reward.Upgrade);
	}
	else if (Reward.Content == EPlanetRewardContent::Unlock)
	{
		Unlock(*Reward.Cargo);
	}
}

bool USKKBProgressionComponent::RaiseLevel(const EShipUpgrade Upgrade)
{
	int32& Level = Levels[static_cast<int32>(Upgrade)];
	if (Level >= ShipUpgrade::MaxLevel)
	{
		return false;
	}
	++Level;
	ReassignUsedUpRewards();
	OnUpgradeRaised.Broadcast(Upgrade, Level);
	OnProgressionChanged.Broadcast();
	return true;
}

bool USKKBProgressionComponent::Unlock(const UCargoTypeDefinition& Cargo)
{
	if (IsUnlocked(&Cargo))
	{
		return false;
	}
	UnlockedCargos.Add(&Cargo);
	ReassignUsedUpRewards();
	OnCargoUnlocked.Broadcast(Cargo);
	OnProgressionChanged.Broadcast();
	return true;
}

int32 USKKBProgressionComponent::UnlockAllCargos()
{
	int32 UnlockedCount = 0;
	for (const UCargoTypeDefinition* Cargo : CollectLockableCargos())
	{
		UnlockedCount += Unlock(*Cargo) ? 1 : 0;
	}
	return UnlockedCount;
}

void USKKBProgressionComponent::RaiseAllUpgrades()
{
	for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
	{
		while (RaiseLevel(static_cast<EShipUpgrade>(Index))) {}
	}
}
