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

namespace ProgressionDeal
{
	template <typename ElementType>
	void Shuffle(TArray<ElementType>& Elements, FRandomStream& Stream)
	{
		for (int32 Index = Elements.Num() - 1; Index > 0; --Index)
		{
			Elements.Swap(Index, Stream.RandRange(0, Index));
		}
	}

	TArray<TOptional<EShipUpgrade>> DealUpgrades(const int32 PlanetCount, FRandomStream& Stream)
	{
		TArray<TOptional<EShipUpgrade>> Deck;
		for (int32 Upgrade = 0; Upgrade < ShipUpgrade::Count; ++Upgrade)
		{
			for (int32 Level = 0; Level < ShipUpgrade::MaxLevel; ++Level)
			{
				Deck.Add(static_cast<EShipUpgrade>(Upgrade));
			}
		}
		// Empty cards, so the planets without an upgrade are spread instead of being the last ones dealt.
		Deck.SetNum(FMath::Max(Deck.Num(), PlanetCount));
		Shuffle(Deck, Stream);
		Deck.SetNum(PlanetCount);
		return Deck;
	}

	TArray<TArray<int32>> DealUnlocks(const TConstArrayView<int32> UnlockPlanetCounts, const int32 CargoCount, FRandomStream& Stream)
	{
		TArray<int32> Ring;
		for (int32 Cargo = 0; Cargo < CargoCount; ++Cargo)
		{
			Ring.Add(Cargo);
		}
		Shuffle(Ring, Stream);

		TArray<TArray<int32>> Dealt;
		int32 Cursor = 0;
		for (const int32 PlanetCount : UnlockPlanetCounts)
		{
			TArray<int32>& System = Dealt.AddDefaulted_GetRef();
			for (int32 Planet = 0; Planet < PlanetCount; ++Planet)
			{
				System.Add(Planet < CargoCount ? Ring[(Cursor + Planet) % CargoCount] : INDEX_NONE);
			}
			Cursor += FMath::Min(PlanetCount, CargoCount);
		}
		return Dealt;
	}
}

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
	const FPlanetReward* Reward = PlanetRewards.Find(Planet);
	return Reward ? *Reward : FPlanetReward();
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

	TArray<const APlanet*> UpgradePlanets;
	TArray<TArray<const APlanet*>> UnlockPlanets;
	TArray<int32> UnlockPlanetCounts;
	for (const AStellarSystemActor* System : Systems)
	{
		TArray<const APlanet*>& SystemUnlocks = UnlockPlanets.AddDefaulted_GetRef();
		for (const FPlanetAttributes& Row : System->PlanetAttributes->Planets)
		{
			if (const APlanet* Planet = System->FindPlanet(Row.PlanetId))
			{
				(Row.RewardType == EPlanetRewardType::Unlock ? SystemUnlocks : UpgradePlanets).Add(Planet);
			}
		}
		UnlockPlanetCounts.Add(SystemUnlocks.Num());
	}

	const TArray<TOptional<EShipUpgrade>> DealtUpgrades = ProgressionDeal::DealUpgrades(UpgradePlanets.Num(), Stream);
	for (int32 Index = 0; Index < UpgradePlanets.Num(); ++Index)
	{
		if (DealtUpgrades[Index])
		{
			PlanetRewards.Add(UpgradePlanets[Index], { EPlanetRewardContent::Upgrade, *DealtUpgrades[Index], nullptr });
		}
	}

	const TArray<const UCargoTypeDefinition*> Lockable = CollectLockableCargos();
	const TArray<TArray<int32>> DealtUnlocks = ProgressionDeal::DealUnlocks(UnlockPlanetCounts, Lockable.Num(), Stream);
	for (int32 System = 0; System < UnlockPlanets.Num(); ++System)
	{
		for (int32 Index = 0; Index < UnlockPlanets[System].Num(); ++Index)
		{
			const int32 Cargo = DealtUnlocks[System][Index];
			if (Cargo != INDEX_NONE)
			{
				PlanetRewards.Add(UnlockPlanets[System][Index], { EPlanetRewardContent::Unlock, EShipUpgrade::PickupRange, Lockable[Cargo] });
			}
		}
	}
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
	OnCargoUnlocked.Broadcast(Cargo);
	OnProgressionChanged.Broadcast();
	return true;
}
