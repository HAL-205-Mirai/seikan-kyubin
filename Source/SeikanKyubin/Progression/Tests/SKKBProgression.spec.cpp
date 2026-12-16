#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoReceiverComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/StringOutputDevice.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FSKKBProgressionSpec, "SKKB.Progression",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	AStellarSystemActor* System = nullptr;
	USKKBProgressionComponent* Progression = nullptr;
	UShipUpgradeDefinition* Upgrades = nullptr;
	UCargoTypeDefinition* NormalCargo = nullptr;
	UCargoTypeDefinition* LockedCargoA = nullptr;
	UCargoTypeDefinition* LockedCargoB = nullptr;

	/** One system of PlanetCount planets; the first UpgradeCount rows are Upgrade planets, the rest Unlock planets. */
	void SpawnSystem(int32 PlanetCount, int32 UpgradeCount)
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(GetTransientPackage());
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		UPlanetAttributeDefinition* Attributes = NewObject<UPlanetAttributeDefinition>(GetTransientPackage());
		Attributes->System = Definition;
		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		}
		Definition->AssignMissingIds();
		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
			Row.PlanetId = Definition->Planets[Index].PlanetId;
			Row.Colour = EPlanetColour::Red;
			Row.SatisfactionTarget = 1;
			Row.RewardType = Index < UpgradeCount ? EPlanetRewardType::Upgrade : EPlanetRewardType::Unlock;
		}
		System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
		System->Definition = Definition;
		System->PlanetAttributes = Attributes;
		System->FinishSpawning(FTransform::Identity);
		System->RebuildBodies();
	}

	/** On Holder: a director whose config offers the three cargos, and the progression component, begun. */
	void BeginProgressionOn(AActor& Holder)
	{
		UOrderDirectorConfig* Config = NewObject<UOrderDirectorConfig>(GetTransientPackage());
		FSystemOrderSettings& Settings = Config->Systems.AddDefaulted_GetRef();
		for (UCargoTypeDefinition* Cargo : { NormalCargo, LockedCargoA, LockedCargoB })
		{
			URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
			Strategy->CargoType = Cargo;
			Settings.Strategies.AddDefaulted_GetRef().Strategy = Strategy;
		}
		DeliveryTest::AddComponent<UOrderDirectorComponent>(Holder)->SetConfig(Config);
		Progression = DeliveryTest::AddComponent<USKKBProgressionComponent>(Holder);
		Progression->SetUpgrades(Upgrades);
		static_cast<UActorComponent*>(Progression)->BeginPlay();
	}

	/** The game state stand-in: a director whose config offers the three cargos, and the progression component, begun. */
	void BeginProgression()
	{
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		BeginProgressionOn(*Holder);
	}

	APlanet* Planet(int32 Index) const
	{
		return System->FindPlanet(System->PlanetAttributes->Planets[Index].PlanetId);
	}

	void Satisfy(int32 Index) const
	{
		Planet(Index)->GetCargoReceiver()->Receive(FVector::ForwardVector);
	}

	FPlanetReward Reward(int32 Index) const
	{
		return Progression->GetPlanetReward(Planet(Index));
	}

	int32 CountPlanetsShowing(const FPlanetReward& Wanted) const
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < System->PlanetAttributes->Planets.Num(); ++Index)
		{
			const FPlanetReward Shown = Reward(Index);
			Count += Shown.Content == Wanted.Content && Shown.Upgrade == Wanted.Upgrade && Shown.Cargo == Wanted.Cargo;
		}
		return Count;
	}

	void MaxUpgrade(EShipUpgrade Upgrade) const
	{
		while (Progression->RaiseLevel(Upgrade)) {}
	}

	void ClaimEverything() const
	{
		Progression->Unlock(*LockedCargoA);
		Progression->Unlock(*LockedCargoB);
		for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
		{
			MaxUpgrade(static_cast<EShipUpgrade>(Index));
		}
	}
END_DEFINE_SPEC(FSKKBProgressionSpec)

void FSKKBProgressionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Upgrades = NewObject<UShipUpgradeDefinition>(GetTransientPackage());
		NormalCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		NormalCargo->bUnlockedAtStart = true;
		LockedCargoA = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		LockedCargoB = NewObject<UCargoTypeDefinition>(GetTransientPackage());
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		System = nullptr;
		Progression = nullptr;
		Upgrades = nullptr;
		NormalCargo = LockedCargoA = LockedCargoB = nullptr;
	});

	Describe("the deal", [this]()
	{
		It("gives every planet a reward of its preferred kind while that kind lasts", [this]()
		{
			SpawnSystem(16, 14);
			BeginProgression();
			for (int32 Index = 0; Index < 16; ++Index)
			{
				const EPlanetRewardContent Preferred = Index < 14 ? EPlanetRewardContent::Upgrade : EPlanetRewardContent::Unlock;
				TestTrue(FString::Printf(TEXT("planet %d"), Index), Reward(Index).Content == Preferred);
			}
		});

		It("spreads the upgrades and the cargos evenly over the planets", [this]()
		{
			SpawnSystem(12, 8);
			BeginProgression();
			for (int32 Upgrade = 0; Upgrade < ShipUpgrade::Count; ++Upgrade)
			{
				TestEqual(TEXT("planets per upgrade"), CountPlanetsShowing({ EPlanetRewardContent::Upgrade, static_cast<EShipUpgrade>(Upgrade), nullptr }), 2);
			}
			for (const UCargoTypeDefinition* Cargo : { LockedCargoA, LockedCargoB })
			{
				TestEqual(TEXT("planets per cargo"), CountPlanetsShowing({ EPlanetRewardContent::Unlock, EShipUpgrade::PickupRange, Cargo }), 2);
			}
		});
	});

	Describe("a used-up reward", [this]()
	{
		It("moves the other planets off a claimed cargo and keeps the satisfied planet's record", [this]()
		{
			SpawnSystem(4, 0);
			BeginProgression();
			const UCargoTypeDefinition* Claimed = Reward(0).Cargo;
			const UCargoTypeDefinition* Other = Claimed == LockedCargoA ? LockedCargoB : LockedCargoA;

			Satisfy(0);
			TestTrue(TEXT("the claiming planet keeps it"), Reward(0).Cargo == Claimed);
			for (int32 Index = 1; Index < 4; ++Index)
			{
				TestTrue(FString::Printf(TEXT("planet %d shows the other cargo"), Index), Reward(Index).Cargo == Other);
			}
		});

		It("falls back to the other kind", [this]()
		{
			SpawnSystem(2, 0);
			BeginProgression();
			Progression->Unlock(*LockedCargoA);
			Progression->Unlock(*LockedCargoB);
			for (int32 Index = 0; Index < 2; ++Index)
			{
				TestTrue(FString::Printf(TEXT("planet %d shows an upgrade"), Index), Reward(Index).Content == EPlanetRewardContent::Upgrade);
			}
		});

		It("moves the unsatisfied planets off a maxed upgrade", [this]()
		{
			SpawnSystem(8, 8);
			BeginProgression();
			const EShipUpgrade Upgrade = Reward(0).Upgrade;
			Satisfy(0);
			MaxUpgrade(Upgrade);
			TestEqual(TEXT("only the satisfied planet shows it"), CountPlanetsShowing({ EPlanetRewardContent::Upgrade, Upgrade, nullptr }), 1);
			TestTrue(TEXT("the satisfied planet keeps it"), Reward(0).Upgrade == Upgrade);
		});

		It("leaves no planet with a reward only when everything is claimed", [this]()
		{
			SpawnSystem(3, 1);
			BeginProgression();
			Progression->Unlock(*LockedCargoA);
			Progression->Unlock(*LockedCargoB);
			for (int32 Index = 1; Index < ShipUpgrade::Count; ++Index)
			{
				MaxUpgrade(static_cast<EShipUpgrade>(Index));
			}
			const EShipUpgrade Last = static_cast<EShipUpgrade>(0);
			TestEqual(TEXT("all show the last upgrade"), CountPlanetsShowing({ EPlanetRewardContent::Upgrade, Last, nullptr }), 3);

			MaxUpgrade(Last);
			TestEqual(TEXT("all empty"), CountPlanetsShowing(FPlanetReward()), 3);
		});
	});

	It("deals an upgrade to an Upgrade planet and different locked cargos to a system's Unlock planets", [this]()
	{
		SpawnSystem(3, 1);
		BeginProgression();
		TestTrue(TEXT("upgrade planet"), Progression->GetPlanetReward(Planet(0)).Content == EPlanetRewardContent::Upgrade);
		const FPlanetReward First = Progression->GetPlanetReward(Planet(1));
		const FPlanetReward Second = Progression->GetPlanetReward(Planet(2));
		TestTrue(TEXT("first unlock planet"), First.Content == EPlanetRewardContent::Unlock);
		TestTrue(TEXT("second unlock planet"), Second.Content == EPlanetRewardContent::Unlock);
		TestTrue(TEXT("different cargos"), First.Cargo != Second.Cargo);
		for (const UCargoTypeDefinition* Cargo : { First.Cargo, Second.Cargo })
		{
			TestTrue(TEXT("a locked cargo"), Cargo == LockedCargoA || Cargo == LockedCargoB);
		}
	});

	It("raises the dealt upgrade one level when its planet is satisfied, once", [this]()
	{
		SpawnSystem(1, 1);
		BeginProgression();
		const EShipUpgrade Upgrade = Progression->GetPlanetReward(Planet(0)).Upgrade;
		int32 ChangedCount = 0;
		Progression->OnProgressionChanged.AddLambda([&ChangedCount]() { ++ChangedCount; });
		TestEqual(TEXT("level 0 reads the base value"), Progression->GetUpgradeValue(Upgrade, 123.f), 123.f);

		Satisfy(0);
		TestEqual(TEXT("level"), Progression->GetLevel(Upgrade), 1);
		TestEqual(TEXT("level 1 reads the definition"), Progression->GetUpgradeValue(Upgrade, 123.f), Upgrades->GetValue(Upgrade, 1, 123.f));
		TestNotEqual(TEXT("the definition's value differs from the base"), Progression->GetUpgradeValue(Upgrade, 123.f), 123.f);
		Satisfy(0);
		TestEqual(TEXT("an extra cargo"), Progression->GetLevel(Upgrade), 1);
		TestEqual(TEXT("changes reported"), ChangedCount, 1);
	});

	It("broadcasts OnUpgradeRaised with the new level, and not at MaxLevel or on Reset", [this]()
	{
		SpawnSystem(0, 0);
		BeginProgression();
		TArray<TPair<EShipUpgrade, int32>> Raised;
		Progression->OnUpgradeRaised.AddLambda([&Raised](EShipUpgrade Upgrade, int32 NewLevel) { Raised.Add({ Upgrade, NewLevel }); });

		Progression->RaiseLevel(EShipUpgrade::Turning);
		Progression->RaiseLevel(EShipUpgrade::Turning);
		if (!TestEqual(TEXT("two raises"), Raised.Num(), 2)) return;
		TestTrue(TEXT("first upgrade"), Raised[0].Key == EShipUpgrade::Turning);
		TestEqual(TEXT("first level"), Raised[0].Value, 1);
		TestEqual(TEXT("next level"), Raised[1].Value, 2);

		MaxUpgrade(EShipUpgrade::Turning);
		TestEqual(TEXT("one per level up to MaxLevel"), Raised.Num(), ShipUpgrade::MaxLevel);
		TestFalse(TEXT("refused at MaxLevel"), Progression->RaiseLevel(EShipUpgrade::Turning));
		TestEqual(TEXT("nothing at MaxLevel"), Raised.Num(), ShipUpgrade::MaxLevel);

		Progression->Reset();
		TestEqual(TEXT("nothing on Reset"), Raised.Num(), ShipUpgrade::MaxLevel);
	});

	It("unlocks the dealt cargo when its planet is satisfied", [this]()
	{
		SpawnSystem(1, 0);
		BeginProgression();
		const UCargoTypeDefinition* Cargo = Progression->GetPlanetReward(Planet(0)).Cargo;
		if (!TestNotNull(TEXT("dealt cargo"), Cargo)) return;
		const UCargoTypeDefinition* Reported = nullptr;
		Progression->OnCargoUnlocked.AddLambda([&Reported](const UCargoTypeDefinition& Unlocked) { Reported = &Unlocked; });
		TestTrue(TEXT("unlocked at start"), Progression->IsUnlocked(NormalCargo));
		TestFalse(TEXT("locked before"), Progression->IsUnlocked(Cargo));

		Satisfy(0);
		TestTrue(TEXT("unlocked"), Progression->IsUnlocked(Cargo));
		TestTrue(TEXT("reported"), Reported == Cargo);
		TestFalse(TEXT("the other cargo stays locked"), Progression->IsUnlocked(Cargo == LockedCargoA ? LockedCargoB : LockedCargoA));
	});

	It("gives nothing from a planet that holds nothing", [this]()
	{
		SpawnSystem(1, 0);
		BeginProgression();
		ClaimEverything();
		int32 ChangedCount = 0;
		Progression->OnProgressionChanged.AddLambda([&ChangedCount]() { ++ChangedCount; });
		Satisfy(0);
		TestEqual(TEXT("no change"), ChangedCount, 0);
	});

	It("labels a reward and the round's status for the debug text", [this]()
	{
		UCargoTypeDefinition* Frozen = NewObject<UCargoTypeDefinition>(GetTransientPackage(), TEXT("DA_CargoType_SpecFrozen"));
		TestEqual(TEXT("upgrade"), ProgressionDebug::RewardLabel({ EPlanetRewardContent::Upgrade, EShipUpgrade::MaxSpeed, nullptr }), TEXT("MaxSpeed"));
		TestEqual(TEXT("unlock"), ProgressionDebug::RewardLabel({ EPlanetRewardContent::Unlock, EShipUpgrade::PickupRange, Frozen }), TEXT("SpecFrozen"));
		TestEqual(TEXT("nothing"), ProgressionDebug::RewardLabel(FPlanetReward()), TEXT("-"));

		SpawnSystem(0, 0);
		BeginProgression();
		TestEqual(TEXT("at start"), ProgressionDebug::StatusLine(*Progression), TEXT("PickupRange 0  MaxSpeed 0  Afterburner 0  Turning 0  |  -"));
		Progression->RaiseLevel(EShipUpgrade::Turning);
		Progression->Unlock(*Frozen);
		TestEqual(TEXT("after rewards"), ProgressionDebug::StatusLine(*Progression), TEXT("PickupRange 0  MaxSpeed 0  Afterburner 0  Turning 1  |  SpecFrozen"));
	});

	It("clears every level and unlock on Reset and deals again", [this]()
	{
		SpawnSystem(2, 1);
		BeginProgression();
		const EShipUpgrade Upgrade = Progression->GetPlanetReward(Planet(0)).Upgrade;
		const UCargoTypeDefinition* Cargo = Progression->GetPlanetReward(Planet(1)).Cargo;
		Satisfy(0);
		Satisfy(1);
		TestEqual(TEXT("level before"), Progression->GetLevel(Upgrade), 1);
		TestTrue(TEXT("unlocked before"), Progression->IsUnlocked(Cargo));

		ClaimEverything();
		Progression->Reset();
		for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
		{
			TestEqual(TEXT("level after"), Progression->GetLevel(static_cast<EShipUpgrade>(Index)), 0);
		}
		TestFalse(TEXT("locked after"), Progression->IsUnlocked(Cargo));
		TestTrue(TEXT("dealt again"), Progression->GetPlanetReward(Planet(0)).Content == EPlanetRewardContent::Upgrade);
		TestTrue(TEXT("dealt again"), Progression->GetPlanetReward(Planet(1)).Content == EPlanetRewardContent::Unlock);
	});

	It("unlocks every lockable cargo from UnlockAllCargos, once", [this]()
	{
		SpawnSystem(0, 0);
		BeginProgression();
		TestEqual(TEXT("newly unlocked"), Progression->UnlockAllCargos(), 2);
		TestTrue(TEXT("cargo A"), Progression->IsUnlocked(LockedCargoA));
		TestTrue(TEXT("cargo B"), Progression->IsUnlocked(LockedCargoB));
		TestEqual(TEXT("idempotent"), Progression->UnlockAllCargos(), 0);
	});

	It("raises every upgrade to MaxLevel from RaiseAllUpgrades", [this]()
	{
		SpawnSystem(0, 0);
		BeginProgression();
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Progression->RaiseAllUpgrades();
			for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
			{
				TestEqual(TEXT("level"), Progression->GetLevel(static_cast<EShipUpgrade>(Index)), ShipUpgrade::MaxLevel);
			}
		}
	});

	It("runs the skkb.Progression commands on the game state's progression", [this]()
	{
		SpawnSystem(0, 0);
		FStringOutputDevice NoRoundOutput;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Progression.UnlockAllCargos"), NoRoundOutput, World));
		TestTrue(TEXT("no round"), NoRoundOutput.Contains(TEXT("skkb.Progression.UnlockAllCargos: a running round only")));

		AGameStateBase* GameState = World->SpawnActor<AGameStateBase>();
		World->SetGameState(GameState);
		BeginProgressionOn(*GameState);

		FStringOutputDevice UnlockOutput;
		TestTrue(TEXT("the unlock command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Progression.UnlockAllCargos"), UnlockOutput, World));
		TestTrue(TEXT("reports the count"), UnlockOutput.Contains(TEXT("2 unlocked;")));
		TestTrue(TEXT("cargo A"), Progression->IsUnlocked(LockedCargoA));
		TestTrue(TEXT("cargo B"), Progression->IsUnlocked(LockedCargoB));

		FStringOutputDevice UpgradeOutput;
		TestTrue(TEXT("the upgrade command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Progression.UpgradeAll"), UpgradeOutput, World));
		TestTrue(TEXT("reports MaxLevel"), UpgradeOutput.Contains(TEXT("PickupRange 3")));
		TestEqual(TEXT("turning"), Progression->GetLevel(EShipUpgrade::Turning), ShipUpgrade::MaxLevel);

		Progression->Reset();
		FStringOutputDevice AllOutput;
		TestTrue(TEXT("the unlock-all command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.Progression.UnlockAll"), AllOutput, World));
		TestTrue(TEXT("cargo A"), Progression->IsUnlocked(LockedCargoA));
		TestEqual(TEXT("pickup range"), Progression->GetLevel(EShipUpgrade::PickupRange), ShipUpgrade::MaxLevel);

		FStringOutputDevice UsageOutput;
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.Progression.UnlockAll extra"), UsageOutput, World);
		TestTrue(TEXT("names the usage"), UsageOutput.Contains(TEXT("Usage: skkb.Progression.UnlockAll")));
	});
}

#endif
