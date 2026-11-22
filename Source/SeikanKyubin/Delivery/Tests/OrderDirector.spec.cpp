#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderDirectorSpec, "SKKB.Delivery.OrderDirector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	UOrderDirectorComponent* Director = nullptr;
	UOrderDirectorConfig* Config = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;

	UStellarSystemDefinition* MakeDefinition(int32 PlanetCount) const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(GetTransientPackage());
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			FPlanetDefinition& Planet = Definition->Planets.AddDefaulted_GetRef();
			Planet.PlanetClass = APlanet::StaticClass();
			Planet.InitialPhaseDeg = Index * 90.f;
		}
		Definition->AssignMissingIds();
		return Definition;
	}

	// The system builds its planets from APlanet's class, whose runtime defaults a spawned planet does not copy.
	AStellarSystemActor* SpawnSystem(UStellarSystemDefinition* Definition)
	{
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
		System->Definition = Definition;
		System->FinishSpawning(FTransform::Identity);
		System->RebuildBodies();
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : System->GetPlanets())
		{
			PlanetVisual->ApplyTo(*Entry.Value);
			Entry.Value->ExecuteConstruction(Entry.Value->GetActorTransform(), nullptr, nullptr);
			TestTrue(*FString::Printf(TEXT("%s can capture"), *Entry.Key.ToString()), Entry.Value->CanCapture());
		}
		TestEqual(TEXT("planets built"), System->GetPlanets().Num(), Definition->Planets.Num());
		return System;
	}

	const TArray<TObjectPtr<UDeliveryOrder>>& Orders() const
	{
		return Round.Board->GetOrders();
	}

END_DEFINE_SPEC(FOrderDirectorSpec)

void FOrderDirectorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		Round = DeliveryTest::SpawnRound(World);
		if (TestNotNull(TEXT("board"), Round.Board))
		{
			Director = DeliveryTest::AddComponent<UOrderDirectorComponent>(*Round.Board->GetOwner());
		}
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		Strategy->CargoType = CargoType;
		Config = NewObject<UOrderDirectorConfig>(GetTransientPackage());
		Config->Strategy = Strategy;
		if (Director)
		{
			Director->SetConfig(Config);
		}
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Round = {};
		Director = nullptr;
		Config = nullptr;
		CargoType = nullptr;
		PlanetVisual.Reset();
	});

	It("adds one order of the strategy's cargo type to an empty board", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };

		TestTrue(TEXT("offered"), Director->TryOfferOrder());
		if (TestEqual(TEXT("orders"), Orders().Num(), 1))
		{
			const UDeliveryOrder* Order = Orders()[0];
			TestTrue(TEXT("cargo type"), Order->GetCargoType() == CargoType);
			TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, Home->GetFName());
			TestTrue(TEXT("distinct places"), Order->GetPickupPlace() != Order->GetDestinations()[0].Place);
		}
	});

	It("adds no order while the board has one", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		Round.Board->Add(nullptr, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));

		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 1);
	});

	It("never chooses a planet of a system outside AllowedSystems", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(2);
		UStellarSystemDefinition* Other = MakeDefinition(3);
		SpawnSystem(Home);
		SpawnSystem(Other);
		Config->AllowedSystems = { Home };

		const TArray<FDeliveryPlaceRef> Candidates = Director->CollectCandidates();
		TestEqual(TEXT("candidates"), Candidates.Num(), 2);
		for (const FDeliveryPlaceRef& Place : Candidates)
		{
			TestEqual(TEXT("candidate system"), Place.SystemId, Home->GetFName());
		}
		if (TestTrue(TEXT("offered"), Director->TryOfferOrder()))
		{
			const UDeliveryOrder* Order = Orders()[0];
			TestEqual(TEXT("pickup system"), Order->GetPickupPlace().SystemId, Home->GetFName());
			TestEqual(TEXT("destination system"), Order->GetDestinations()[0].Place.SystemId, Home->GetFName());
		}
	});

	It("adds no order when AllowedSystems is empty", [this]()
	{
		SpawnSystem(MakeDefinition(3));
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order without a strategy", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		Config->Strategy = nullptr;
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order without a config", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(3);
		SpawnSystem(Home);
		Director->SetConfig(nullptr);
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});

	It("adds no order when fewer than two planets can be chosen", [this]()
	{
		UStellarSystemDefinition* Home = MakeDefinition(1);
		SpawnSystem(Home);
		Config->AllowedSystems = { Home };
		TestFalse(TEXT("offered"), Director->TryOfferOrder());
		TestEqual(TEXT("orders"), Orders().Num(), 0);
	});
}

#endif
