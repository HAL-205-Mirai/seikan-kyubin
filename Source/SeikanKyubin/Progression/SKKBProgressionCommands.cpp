#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

#if !UE_BUILD_SHIPPING

namespace
{
	/** Planet IDs repeat between systems: the planet with this ID that is nearest to the player's pawn. */
	APlanet* FindNearestPlanet(UWorld* World, const FName PlanetId)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		const FVector From = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
		APlanet* Nearest = nullptr;
		for (TActorIterator<AStellarSystemActor> System(World); System; ++System)
		{
			APlanet* Planet = System->FindPlanet(PlanetId);
			if (Planet && (!Nearest || FVector::DistSquared(From, Planet->GetActorLocation()) < FVector::DistSquared(From, Nearest->GetActorLocation())))
			{
				Nearest = Planet;
			}
		}
		return Nearest;
	}

	void SatisfyCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(World);
		if (!Progression || Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: skkb.Progression.Satisfy <PlanetId>, in a running round"));
			return;
		}
		const APlanet* Planet = FindNearestPlanet(World, FName(*Args[0]));
		UCargoReceiverComponent* Receiver = Planet ? Planet->GetCargoReceiver() : nullptr;
		if (!Receiver || Receiver->Satisfaction >= Receiver->SatisfactionTarget)
		{
			Out.Logf(TEXT("skkb.Progression.Satisfy: no unsatisfied planet %s"), *Args[0]);
			return;
		}
		// The last cargo goes through Receive, so the reward takes the game's own path; cargo in flight keeps its count.
		const int32 InFlight = Receiver->InFlight;
		Receiver->Satisfaction = Receiver->SatisfactionTarget - 1;
		Receiver->Receive(FVector::ForwardVector);
		Receiver->InFlight = InFlight;
		Out.Logf(TEXT("skkb.Progression.Satisfy: %s gave %s; %s"), *Planet->GetName(),
			*ProgressionDebug::RewardLabel(Progression->GetPlanetReward(Planet)), *ProgressionDebug::StatusLine(*Progression));
	}

	void ResetCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(World);
		if (!Progression)
		{
			Out.Logf(TEXT("skkb.Progression.Reset: a running round only"));
			return;
		}
		World->GetSubsystem<UCargoReceiverSubsystem>()->ResetAllSatisfaction();
		Progression->Reset();
		Out.Logf(TEXT("skkb.Progression.Reset: %s"), *ProgressionDebug::StatusLine(*Progression));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SatisfyConsoleCommand(
		TEXT("skkb.Progression.Satisfy"),
		TEXT("skkb.Progression.Satisfy <PlanetId>: fills the satisfaction of the nearest planet with this ID, which gives its reward."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SatisfyCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ResetConsoleCommand(
		TEXT("skkb.Progression.Reset"),
		TEXT("skkb.Progression.Reset: clears every planet's satisfaction, every upgrade level and unlock, and deals the rewards again."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ResetCommand));

	void UnlockAllCargosCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: skkb.Progression.UnlockAllCargos"));
			return;
		}
		USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(World);
		if (!Progression)
		{
			Out.Logf(TEXT("skkb.Progression.UnlockAllCargos: a running round only"));
			return;
		}
		const int32 UnlockedCount = Progression->UnlockAllCargos();
		Out.Logf(TEXT("skkb.Progression.UnlockAllCargos: %d unlocked; %s"), UnlockedCount,
			*ProgressionDebug::StatusLine(*Progression));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice UnlockAllCargosConsoleCommand(
		TEXT("skkb.Progression.UnlockAllCargos"),
		TEXT("skkb.Progression.UnlockAllCargos: unlocks every cargo the order director config offers, ignoring the cargo lock."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&UnlockAllCargosCommand));

	void UpgradeAllCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: skkb.Progression.UpgradeAll"));
			return;
		}
		USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(World);
		if (!Progression)
		{
			Out.Logf(TEXT("skkb.Progression.UpgradeAll: a running round only"));
			return;
		}
		Progression->RaiseAllUpgrades();
		Out.Logf(TEXT("skkb.Progression.UpgradeAll: %s"), *ProgressionDebug::StatusLine(*Progression));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice UpgradeAllConsoleCommand(
		TEXT("skkb.Progression.UpgradeAll"),
		TEXT("skkb.Progression.UpgradeAll: raises every ship upgrade to MaxLevel."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&UpgradeAllCommand));

	void UnlockAllCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: skkb.Progression.UnlockAll"));
			return;
		}
		USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(World);
		if (!Progression)
		{
			Out.Logf(TEXT("skkb.Progression.UnlockAll: a running round only"));
			return;
		}
		Progression->UnlockAllCargos();
		Progression->RaiseAllUpgrades();
		Out.Logf(TEXT("skkb.Progression.UnlockAll: %s"), *ProgressionDebug::StatusLine(*Progression));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice UnlockAllConsoleCommand(
		TEXT("skkb.Progression.UnlockAll"),
		TEXT("skkb.Progression.UnlockAll: unlocks every cargo and raises every ship upgrade to MaxLevel."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&UnlockAllCommand));
}

#endif
