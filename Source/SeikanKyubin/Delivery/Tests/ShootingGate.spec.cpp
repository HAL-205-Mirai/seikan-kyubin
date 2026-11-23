#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"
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

	/** The bare ship's body has no physics body; the engine's cube gives it one to hold a velocity. */
	void SetShipVelocity(const FVector& VelocityCmS)
	{
		if (!Ship->GetBody()->HasValidPhysicsState())
		{
			Ship->GetBody()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		}
		Ship->GetBody()->SetPhysicsLinearVelocity(VelocityCmS);
	}

	static constexpr float FieldRadiusCm = 3000.f;
	static constexpr float MaxPullAccelMs2 = 8.f;

	void UseSnap() const
	{
		Gate->Tuning->FieldRadiusCm = FieldRadiusCm;
		Gate->Tuning->MaxPullAccelMs2 = MaxPullAccelMs2;
		Gate->Tuning->MaxPullSpeedMs = 5.f;
		Gate->Tuning->CenteringTimeS = 2.f;
		Gate->Tuning->CenteringLeadS = 0.5f;
		Gate->Tuning->AlignAssist = 0.5f;
		Gate->Tuning->AlignFullErrorDeg = 10.f;
	}

	/** Puts the ship at Offset from the gate's centre with the given velocity and steps the gate once. */
	void StepShipAt(const FVector& Offset, const FVector& VelocityCmS = FVector::ZeroVector)
	{
		SetShipVelocity(VelocityCmS);
		MoveShipTo(GateLocation + Offset);
		Gate->CheckShipCrossing(*Ship);
	}

	bool HasPull(FVector& OutTargetMs, float& OutRateMs2) const
	{
		return Ship->GetCarryTarget(SKKBShipReasons::ShootingGatePull, OutTargetMs, OutRateMs2);
	}

	bool HasPull() const
	{
		FVector TargetMs;
		float RateMs2 = 0.f;
		return HasPull(TargetMs, RateMs2);
	}

	bool HasSteerBias() const
	{
		float Turn = 0.f;
		float Pitch = 0.f;
		return Ship->GetSteerBias(Turn, Pitch);
	}

	/** Makes the ship player 0's and lets the gate bind to it, as its Tick does in play. */
	void PossessShipAndBindGate()
	{
		APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity);
		Controller->Possess(Ship);
		Gate->Tick(0.f);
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

	It("launches the cargo along the ship's forward, not the gate's axis", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		Ship->SetActorRotation(FRotator(0.0, 30.0, 0.0), ETeleportType::TeleportPhysics);
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		if (TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
		{
			const FVector Recorded = Shots()->GetShots()[0].StartDirection;
			TestTrue(*FString::Printf(TEXT("start direction %s"), *Recorded.ToString()),
				Recorded.Equals(Ship->GetActorForwardVector(), 1.e-6));
		}
	});

	It("launches nothing for a crossing against the axis: the cargo stays in the hold and the order stays Carrying", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		Gate->Tuning->BoostSpeedMs = 30.f;
		FlyThroughGate(GateLocation + FVector(1000.0, 0.0, 0.0), GateLocation - FVector(1000.0, 0.0, 0.0));
		TestEqual(TEXT("launched facts"), CountFacts(DeliveryTags::CargoLaunched), 0);
		TestEqual(TEXT("hold items"), Ship->GetCargoHold()->GetItems().Num(), 1);
		TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 0);
		const TArray<FCargoItem> Items = Ship->GetCargoHold()->GetItems();
		const UDeliveryOrder* Order = Items.Num() > 0 ? GameState->GetOrderBoard()->FindOrder(Items[0].OrderId) : nullptr;
		if (TestNotNull(TEXT("order"), Order))
		{
			TestEqual(TEXT("state"), static_cast<int32>(Order->GetState()), static_cast<int32>(EOrderState::Carrying));
		}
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

	It("draws a ship at rest in the field onto the axis and toward the disc, at the accel limit times the strength", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		const FVector Offset(-1000.0, 300.0, 0.0);
		StepShipAt(Offset);
		FVector TargetMs;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the pull"), HasPull(TargetMs, RateMs2));
		TestTrue(*FString::Printf(TEXT("target %s points to the axis and through the disc"), *TargetMs.ToString()),
			TargetMs.Equals(FVector(5.0, -1.5, 0.0), 1.e-4));
		const double ExpectedDepth = (FieldRadiusCm - Offset.Size()) / (FieldRadiusCm - GateRadiusCm);
		TestEqual(TEXT("rate"), RateMs2, static_cast<float>(MaxPullAccelMs2 * ExpectedDepth), 1.e-3f);
	});

	It("draws a ship behind the disc back through it", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(1000.0, 300.0, 0.0), FVector(-50000.0, 0.0, 0.0));
		FVector TargetMs;
		float RateMs2 = 0.f;
		TestTrue(TEXT("the ship has the pull"), HasPull(TargetMs, RateMs2));
		TestTrue(*FString::Printf(TEXT("target %s"), *TargetMs.ToString()), TargetMs.Equals(FVector(-5.0, -1.5, 0.0), 1.e-4));
	});

	It("does not pull a ship leaving the disc at 2 m/s, on either side", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(-1000.0, 300.0, 0.0), FVector(-200.0, 0.0, 0.0));
		TestFalse(TEXT("before the disc"), HasPull());
		StepShipAt(FVector(1000.0, 300.0, 0.0), FVector(200.0, 0.0, 0.0));
		TestFalse(TEXT("behind the disc"), HasPull());
	});

	It("does not pull a ship outside the field", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(-3500.0, 0.0, 0.0));
		TestFalse(TEXT("the pull"), HasPull());
		TestFalse(TEXT("the steer bias"), HasSteerBias());
	});

	It("pushes the nose toward the gate direction while the pull acts", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		Ship->SetActorRotation(FRotator(0.0, 30.0, 0.0), ETeleportType::TeleportPhysics);
		StepShipAt(FVector(1000.0, 300.0, 0.0));
		float Turn = 0.f;
		float Pitch = 0.f;
		if (!TestTrue(TEXT("the ship has the steer bias"), Ship->GetSteerBias(Turn, Pitch)))
		{
			return;
		}
		const FVector2D Expected = ShootingGateMath::AlignBias(Ship->GetFlightForward(), -FVector::ForwardVector, 0.5, 10.0);
		TestFalse(TEXT("the push is not zero"), Expected.IsNearlyZero());
		TestEqual(TEXT("turn"), Turn, static_cast<float>(Expected.X), 1.e-4f);
		TestEqual(TEXT("pitch"), Pitch, static_cast<float>(Expected.Y), 1.e-4f);
	});

	It("sets no steer bias when AlignAssist is 0", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		Gate->Tuning->AlignAssist = 0.f;
		Ship->SetActorRotation(FRotator(0.0, 30.0, 0.0), ETeleportType::TeleportPhysics);
		StepShipAt(FVector(-1000.0, 300.0, 0.0));
		TestTrue(TEXT("the pull"), HasPull());
		TestFalse(TEXT("the steer bias"), HasSteerBias());
	});

	It("clears the pull and the steer bias when the ship turns away and when it leaves the field", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(-1000.0, 300.0, 0.0));
		TestTrue(TEXT("pulled"), HasPull() && HasSteerBias());
		StepShipAt(FVector(-1000.0, 300.0, 0.0), FVector(-200.0, 0.0, 0.0));
		TestFalse(TEXT("pull after turning away"), HasPull());
		TestFalse(TEXT("steer bias after turning away"), HasSteerBias());

		StepShipAt(FVector(-1000.0, 300.0, 0.0));
		TestTrue(TEXT("pulled again"), HasPull() && HasSteerBias());
		StepShipAt(FVector(-3500.0, 0.0, 0.0));
		TestFalse(TEXT("pull after leaving"), HasPull());
		TestFalse(TEXT("steer bias after leaving"), HasSteerBias());
	});

	It("does not pull after a crossing until the ship has left the field, then pulls again", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(-1000.0, 0.0, 0.0));
		TestTrue(TEXT("pulled before the crossing"), HasPull());
		StepShipAt(FVector(1000.0, 0.0, 0.0));
		TestFalse(TEXT("pull right after the crossing"), HasPull());
		TestFalse(TEXT("steer bias right after the crossing"), HasSteerBias());
		StepShipAt(FVector(2000.0, 0.0, 0.0));
		TestFalse(TEXT("pull still inside the field"), HasPull());
		StepShipAt(FVector(3500.0, 0.0, 0.0));
		StepShipAt(FVector(1000.0, 0.0, 0.0));
		TestTrue(TEXT("pulled again after leaving the field"), HasPull());
	});

	It("starts the snap's cooldown on a crossing against the axis too", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		StepShipAt(FVector(1000.0, 0.0, 0.0));
		TestTrue(TEXT("pulled before the crossing"), HasPull());
		StepShipAt(FVector(-1000.0, 0.0, 0.0));
		TestFalse(TEXT("pull right after the crossing"), HasPull());
	});

	It("ends the cooldown and the pull on a ship reset", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		PossessShipAndBindGate();
		StepShipAt(FVector(-1000.0, 0.0, 0.0));
		TestTrue(TEXT("pulled"), HasPull() && HasSteerBias());
		Ship->OnReset.Broadcast();
		TestFalse(TEXT("pull after the reset"), HasPull());
		TestFalse(TEXT("steer bias after the reset"), HasSteerBias());

		StepShipAt(FVector(-1000.0, 0.0, 0.0));
		StepShipAt(FVector(1000.0, 0.0, 0.0));
		TestFalse(TEXT("cooling down after the crossing"), HasPull());
		Ship->OnReset.Broadcast();
		StepShipAt(FVector(1000.0, 0.0, 0.0));
		TestTrue(TEXT("pulled after the reset"), HasPull());
	});

	It("steps the snap from the bound player ship's OnBeforeCommand", [this]()
	{
		if (!Ship || !Gate)
		{
			return;
		}
		UseSnap();
		PossessShipAndBindGate();
		SetShipVelocity(FVector::ZeroVector);
		MoveShipTo(GateLocation + FVector(-1000.0, 300.0, 0.0));
		Ship->OnBeforeCommand.Broadcast(0.f);
		TestTrue(TEXT("pulled"), HasPull());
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
