#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "Flight/Game/SKKBGameState.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShootingGateSpec, "SKKB.Delivery.ShootingGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	AShootingGate* Gate = nullptr;
	UCargoTypeDefinition* GateCargo = nullptr;
	TArray<FDeliveryFact> Facts;

	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef TargetPlace = DeliveryTest::MakePlace(TEXT("planet-0"));
	const FVector GateLocation = FVector(10000.0, 0.0, 0.0);
	static constexpr float GateRadiusCm = 500.f;
	static constexpr float ShotDurationS = 1.f;

	void SpawnTargetPlanet() const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, TargetPlace.SystemId);
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
		const FTransform Where(FVector(0.0, 0.0, -5000.0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
		System->Definition = Definition;
		System->FinishSpawning(Where);
	}

	UCargoShotComponent* Shots() const { return GameState->GetCargoShot(); }

	void MoveShipTo(const FVector& Location)
	{
		Ship->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}

	/** Gives the ship gate cargo, then moves it from From to To, checking the gate at both ends. */
	void FlyThroughGate(const FVector& From, const FVector& To)
	{
		const FOrderId Id = GameState->GetOrderBoard()->Add(GateCargo, PickupPlace,
			DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
		GameState->GetOrderBoard()->TryPickup(Id, Ship);
		MoveShipTo(From);
		Gate->CheckShipCrossing(*Ship);
		MoveShipTo(To);
		Gate->CheckShipCrossing(*Ship);
	}

	int32 CountFacts(const FGameplayTag& Type) const
	{
		return Facts.FilterByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; }).Num();
	}

	int32 CountStaticMeshesOnGameState() const
	{
		TArray<UStaticMeshComponent*> Meshes;
		GameState->GetComponents<UStaticMeshComponent>(Meshes);
		return Meshes.Num();
	}

END_DEFINE_SPEC(FShootingGateSpec)

void FShootingGateSpec::Define()
{
	BeforeEach([this]()
	{
		Facts.Reset();
		GateCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		GateCargo->SlotTag = DeliveryTags::CargoSlotSpecial;
		GateCargo->Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		UCargoShotMotion* Motion = NewObject<UCargoShotMotion>(GetTransientPackage());
		Motion->SpeedCmS = 1000000.f;
		Motion->MinDurationS = ShotDurationS;
		Motion->MaxDurationS = ShotDurationS;
		GateCargo->ShotMotion = Motion;

		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		SpawnTargetPlanet();
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (TestNotNull(TEXT("ship"), Ship))
		{
			Ship->DispatchBeginPlay();
		}
		Gate = World->SpawnActor<AShootingGate>(AShootingGate::StaticClass(), FTransform(GateLocation));
		if (TestNotNull(TEXT("gate"), Gate))
		{
			Gate->Tuning = NewObject<UShootingGateTuning>(GetTransientPackage());
			Gate->Tuning->OpeningRadiusCm = GateRadiusCm;
			Gate->DispatchBeginPlay();
		}
		GameState->GetDeliveryEvents()->OnFact.AddLambda([this](const FDeliveryFact& Fact) { Facts.Add(Fact); });
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		GameState = nullptr;
		Ship = nullptr;
		Gate = nullptr;
		GateCargo = nullptr;
		Facts.Reset();
	});

	It("launches the cargo of a ship that crosses the disc along the axis", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 1);
		TestEqual(TEXT("hold items"), Ship->GetCargoHold()->GetItems().Num(), 0);
		TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1);
	});

	It("launches the cargo of a ship that crosses the disc against the axis", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		FlyThroughGate(GateLocation + FVector(1000.0, 0.0, 0.0), GateLocation - FVector(1000.0, 0.0, 0.0));
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 1);
		TestEqual(TEXT("hold items"), Ship->GetCargoHold()->GetItems().Num(), 0);
	});

	It("does nothing for a move that misses the disc", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		const FVector Beside = FVector(0.0, 2.0 * GateRadiusCm, 0.0);
		FlyThroughGate(GateLocation + Beside - FVector(1000.0, 0.0, 0.0), GateLocation + Beside + FVector(1000.0, 0.0, 0.0));
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 0);
		TestEqual(TEXT("hold items"), Ship->GetCargoHold()->GetItems().Num(), 1);
	});

	It("only remembers the location at the first check of a ship", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		const FOrderId Id = GameState->GetOrderBoard()->Add(GateCargo, PickupPlace,
			DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
		GameState->GetOrderBoard()->TryPickup(Id, Ship);
		MoveShipTo(GateLocation);
		Gate->CheckShipCrossing(*Ship);
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 0);
	});

	It("does not count a jump across the disc after ForgetShipLocation", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		const FOrderId Id = GameState->GetOrderBoard()->Add(GateCargo, PickupPlace,
			DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
		GameState->GetOrderBoard()->TryPickup(Id, Ship);
		MoveShipTo(GateLocation - FVector(1000.0, 0.0, 0.0));
		Gate->CheckShipCrossing(*Ship);
		Gate->ForgetShipLocation();
		MoveShipTo(GateLocation + FVector(1000.0, 0.0, 0.0));
		Gate->CheckShipCrossing(*Ship);
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 0);
		TestEqual(TEXT("hold items"), Ship->GetCargoHold()->GetItems().Num(), 1);
	});

	It("registers with the router at BeginPlay and unregisters at EndPlay", [this]()
	{
		if (!Gate)
		{
			return;
		}
		TestTrue(TEXT("registered"), GameState->GetDeliveryRouter()->HasShootingGate());
		Gate->Destroy();
		TestFalse(TEXT("unregistered"), GameState->GetDeliveryRouter()->HasShootingGate());
	});

	It("shows a launched cargo as a mesh until it lands", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
		if (!TestNotNull(TEXT("visual"), Visual))
		{
			return;
		}
		const int32 MeshesBefore = CountStaticMeshesOnGameState();
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		Visual->Refresh();
		TestEqual(TEXT("tracked meshes in flight"), Visual->GetMeshCount(), 1);
		TestEqual(TEXT("mesh components in flight"), CountStaticMeshesOnGameState(), MeshesBefore + 1);

		Shots()->Advance(ShotDurationS + 0.1f);
		Visual->Refresh();
		TestEqual(TEXT("tracked meshes after landing"), Visual->GetMeshCount(), 0);
		TestEqual(TEXT("mesh components after landing"), CountStaticMeshesOnGameState(), MeshesBefore);
	});
}

#endif
