#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoReceiverComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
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

	/** The game state stand-in: a director whose config offers the three cargos, and the progression component, begun. */
	void BeginProgression()
	{
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UOrderDirectorConfig* Config = NewObject<UOrderDirectorConfig>(GetTransientPackage());
		FSystemOrderSettings& Settings = Config->Systems.AddDefaulted_GetRef();
		for (UCargoTypeDefinition* Cargo : { NormalCargo, LockedCargoA, LockedCargoB })
		{
			URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
			Strategy->CargoType = Cargo;
			Settings.Strategies.AddDefaulted_GetRef().Strategy = Strategy;
		}
		DeliveryTest::AddComponent<UOrderDirectorComponent>(*Holder)->SetConfig(Config);
		Progression = DeliveryTest::AddComponent<USKKBProgressionComponent>(*Holder);
		Progression->SetUpgrades(Upgrades);
		static_cast<UActorComponent*>(Progression)->BeginPlay();
	}

	APlanet* Planet(int32 Index) const
	{
		return System->FindPlanet(System->PlanetAttributes->Planets[Index].PlanetId);
	}

	void Satisfy(int32 Index) const
	{
		Planet(Index)->GetCargoReceiver()->Receive(FVector::ForwardVector);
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
		It("gives every upgrade MaxLevel cards and leaves the other planets empty", [this]()
		{
			FRandomStream Stream(7);
			const TArray<TOptional<EShipUpgrade>> Dealt = ProgressionDeal::DealUpgrades(18, Stream);
			TestEqual(TEXT("one entry per planet"), Dealt.Num(), 18);
			int32 Counts[ShipUpgrade::Count] = {};
			int32 EmptyCount = 0;
			for (const TOptional<EShipUpgrade>& Card : Dealt)
			{
				Card ? ++Counts[static_cast<int32>(*Card)] : ++EmptyCount;
			}
			for (const int32 Count : Counts)
			{
				TestEqual(TEXT("cards of one upgrade"), Count, ShipUpgrade::MaxLevel);
			}
			TestEqual(TEXT("empty planets"), EmptyCount, 6);
		});

		It("fills every planet when there are fewer planets than cards", [this]()
		{
			FRandomStream Stream(7);
			const TArray<TOptional<EShipUpgrade>> Dealt = ProgressionDeal::DealUpgrades(5, Stream);
			TestEqual(TEXT("entries"), Dealt.Num(), 5);
			TestFalse(TEXT("no empty planet"), Dealt.Contains(TOptional<EShipUpgrade>()));
		});

		It("deals the same result from the same seed", [this]()
		{
			FRandomStream First(42);
			FRandomStream Second(42);
			TestTrue(TEXT("upgrades"), ProgressionDeal::DealUpgrades(18, First) == ProgressionDeal::DealUpgrades(18, Second));
			TestTrue(TEXT("unlocks"), ProgressionDeal::DealUnlocks({ 2, 3, 1 }, 3, First) == ProgressionDeal::DealUnlocks({ 2, 3, 1 }, 3, Second));
		});

		It("never gives one system a cargo twice and spreads the cargos over the systems", [this]()
		{
			FRandomStream Stream(11);
			const TArray<TArray<int32>> Dealt = ProgressionDeal::DealUnlocks({ 2, 3, 1 }, 3, Stream);
			if (!TestEqual(TEXT("systems"), Dealt.Num(), 3)) return;
			int32 Counts[3] = {};
			for (const TArray<int32>& SystemCargos : Dealt)
			{
				TestEqual(TEXT("distinct in the system"), TSet<int32>(SystemCargos).Num(), SystemCargos.Num());
				for (const int32 Cargo : SystemCargos)
				{
					++Counts[Cargo];
				}
			}
			TestEqual(TEXT("planets of system 0"), Dealt[0].Num(), 2);
			TestEqual(TEXT("planets of system 1"), Dealt[1].Num(), 3);
			for (const int32 Count : Counts)
			{
				TestEqual(TEXT("each cargo held twice"), Count, 2);
			}
		});

		It("leaves the Unlock planets beyond the cargo count empty", [this]()
		{
			FRandomStream Stream(11);
			const TArray<int32> Dealt = ProgressionDeal::DealUnlocks({ 4 }, 2, Stream)[0];
			TestTrue(TEXT("two different cargos"), Dealt[0] != Dealt[1] && Dealt[0] != INDEX_NONE && Dealt[1] != INDEX_NONE);
			TestEqual(TEXT("third planet"), Dealt[2], static_cast<int32>(INDEX_NONE));
			TestEqual(TEXT("fourth planet"), Dealt[3], static_cast<int32>(INDEX_NONE));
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
		// Three Unlock planets for two locked cargos: one holds nothing.
		SpawnSystem(3, 0);
		BeginProgression();
		int32 EmptyIndex = INDEX_NONE;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (Progression->GetPlanetReward(Planet(Index)).Content == EPlanetRewardContent::None)
			{
				EmptyIndex = Index;
			}
		}
		if (!TestNotEqual(TEXT("an empty planet"), EmptyIndex, static_cast<int32>(INDEX_NONE))) return;
		int32 ChangedCount = 0;
		Progression->OnProgressionChanged.AddLambda([&ChangedCount]() { ++ChangedCount; });
		Satisfy(EmptyIndex);
		TestEqual(TEXT("no change"), ChangedCount, 0);
		TestEqual(TEXT("no unlock"), Progression->GetUnlockedCargos().Num(), 0);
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

		Progression->Reset();
		for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
		{
			TestEqual(TEXT("level after"), Progression->GetLevel(static_cast<EShipUpgrade>(Index)), 0);
		}
		TestFalse(TEXT("locked after"), Progression->IsUnlocked(Cargo));
		TestTrue(TEXT("dealt again"), Progression->GetPlanetReward(Planet(0)).Content == EPlanetRewardContent::Upgrade);
		TestTrue(TEXT("dealt again"), Progression->GetPlanetReward(Planet(1)).Content == EPlanetRewardContent::Unlock);
	});
}

#endif
