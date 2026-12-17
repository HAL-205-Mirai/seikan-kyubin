#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/CargoShotCapture.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotPath.h"
#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "Delivery/Round/DeliveryFact.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Flight/Game/SKKBGameState.h"
#include "FlightCoreMath.h"
#include "GameRound/GameRoundClockComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "GameFramework/PlayerController.h"
#include "Ship/GateBubble/SKKBGateBubbleComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Tests/SKKBNiagaraTestHelpers.h"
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

	/** Gives the target planet a sphere so it has a body radius and a capture radius. */
	APlanet* GivePlanetABody() const
	{
		APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
		if (Planet)
		{
			Planet->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		}
		return Planet;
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

	/** Gives the ship gate cargo; returns the mesh the ship's carrier visual made for it, if exactly one. */
	UStaticMeshComponent* PickUpGateCargo(EDestinationKind Kind = EDestinationKind::GateShot)
	{
		TArray<UStaticMeshComponent*> MeshesBefore;
		Ship->GetComponents<UStaticMeshComponent>(MeshesBefore);
		FDeliveryDestination Destination = DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId);
		Destination.Kind = Kind;
		const FOrderId Id = GameState->GetOrderBoard()->Add(GateCargo, PickupPlace, Destination);
		GameState->GetOrderBoard()->TryPickup(Id, Ship);
		TArray<UStaticMeshComponent*> MeshesAfter;
		Ship->GetComponents<UStaticMeshComponent>(MeshesAfter);
		MeshesAfter.RemoveAll([&MeshesBefore](const UStaticMeshComponent* Mesh) { return MeshesBefore.Contains(Mesh); });
		return MeshesAfter.Num() == 1 ? MeshesAfter[0] : nullptr;
	}

	/** Moves the ship from From to To, checking the gate at both ends. */
	void CrossGate(const FVector& From, const FVector& To)
	{
		MoveShipTo(From);
		Gate->CheckShipCrossing(*Ship);
		MoveShipTo(To);
		Gate->CheckShipCrossing(*Ship);
	}

	void FlyThroughGate(const FVector& From, const FVector& To)
	{
		PickUpGateCargo();
		CrossGate(From, To);
	}

	/** The hold then shows nothing, so a launch hands no mesh to the shot visual. */
	void UseShipWithoutCarrierVisual() const
	{
		Ship->GetCargoHold()->SetVisual(TScriptInterface<ICargoCarrierVisual>());
	}

	int32 CountFacts(const FGameplayTag& Type) const
	{
		return Facts.FilterByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; }).Num();
	}

	UNiagaraSystem* StandInEffect = nullptr;
	const FLinearColor LaunchColor = FLinearColor(0.9f, 0.8f, 0.1f, 1.f);
	const FLinearColor TrailColor = FLinearColor(0.1f, 0.5f, 0.9f, 1.f);
	const FLinearColor ImpactColor = FLinearColor(0.2f, 1.f, 0.3f, 1.f);
	const FLinearColor CaptureColor = FLinearColor(0.3f, 0.7f, 0.2f, 1.f);
	static constexpr float ImpactRadiusCm = 50000.f;
	static constexpr float StandInStraightRatio = 0.3f;
	static constexpr float StandInHeightRatio = 0.2f;

	/** Gives the gate cargo's motion the stand-in system for the launch, the trail, the capture and the impact. */
	void UseStandInEffects() const
	{
		UCargoShotMotion* Motion = GateCargo->ShotMotion;
		Motion->LaunchStraightRatio = StandInStraightRatio;
		Motion->CurveHeightRatio = StandInHeightRatio;
		Motion->LaunchEffect = StandInEffect;
		Motion->LaunchColor = LaunchColor;
		Motion->TrailEffect = StandInEffect;
		Motion->TrailColor = TrailColor;
		Motion->CaptureEffect = StandInEffect;
		Motion->CaptureColor = CaptureColor;
		Motion->ImpactEffect = StandInEffect;
		Motion->ImpactColor = ImpactColor;
		Motion->ImpactRadiusCm = ImpactRadiusCm;
	}

	void LaunchShotAndRefresh()
	{
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		GameState->GetCargoShotVisual()->Refresh();
	}

	int32 CountStaticMeshesOnGameState() const
	{
		TArray<UStaticMeshComponent*> Meshes;
		GameState->GetComponents<UStaticMeshComponent>(Meshes);
		return Meshes.Num();
	}

	/** Three linear laps in 1 s, to the right. */
	void UseRoll() const
	{
		Gate->Tuning->RollLaps = 3;
		Gate->Tuning->RollDurationS = 1.f;
		Gate->Tuning->RollEaseFunc = EEasingFunc::Linear;
		Gate->Tuning->RollDirection = EGateRollDirection::Right;
	}

	void CrossAlongAxis()
	{
		CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
	}

	/** The plugin applies the visual offset in the ship's Tick. */
	void TickShip() const
	{
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
	}

	FQuat ModelRotation() const
	{
		return Ship->GetVisualRoot()->GetRelativeRotation().Quaternion();
	}

	/** The model rotation of a level ship rolled right by Deg about its nose (roll right is negative about it). */
	FQuat RolledRight(double Deg) const
	{
		const FQuat MeshFromControl = FlightCoreMath::MeshFromControl(Ship->GetBodyParams());
		return MeshFromControl * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg)) * MeshFromControl.Inverse();
	}

	bool IsModelRolledRight(double Deg) const
	{
		return ModelRotation().Equals(RolledRight(Deg), 1e-4);
	}

	static constexpr float IdleSpinDegS = 30.f;
	static constexpr float PeakSpinDegS = 720.f;
	static constexpr float ChargeDecayS = 0.5f;
	static constexpr float FlashIntensityScale = 4.f;
	static constexpr float FlashWhiteShare = 0.5f;

	void UseStarAndFlash() const
	{
		UShootingGateTuning* Tuning = Gate->Tuning;
		Tuning->StarMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
		Tuning->StarRadiusShare = 0.9f;
		Tuning->StarColor = FLinearColor(1.f, 0.75f, 0.15f, 1.f);
		Tuning->StarIntensity = 4.f;
		Tuning->StarLineWidth = 0.03f;
		Tuning->IdleSpinDegS = IdleSpinDegS;
		Tuning->PeakSpinDegS = PeakSpinDegS;
		Tuning->ChargeExponent = 1.f;
		Tuning->ChargeDecayS = ChargeDecayS;
		Tuning->FlashIntensityScale = FlashIntensityScale;
		Tuning->FlashWhiteShare = FlashWhiteShare;
	}

	/** Degrees the star turned about the gate's axis from From to its rotation now. */
	double StarTurnSinceDeg(const FQuat& From) const
	{
		const FQuat Turn = Gate->GetStar()->GetComponentQuat() * From.Inverse();
		return FMath::RadiansToDegrees(Turn.GetTwistAngle(Gate->GetActorForwardVector()));
	}

	/** The ring's material instances that carry the glow's Intensity and Color, as the flash drives them. */
	TArray<UMaterialInstanceDynamic*> RingGlowMaterials() const
	{
		TArray<UMaterialInstanceDynamic*> Glows;
		TArray<UStaticMeshComponent*> Meshes;
		Gate->GetComponents<UStaticMeshComponent>(Meshes);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetFName() != TEXT("Ring"))
			{
				continue;
			}
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot)))
				{
					Glows.Add(Dynamic);
				}
			}
		}
		return Glows;
	}

	/** Steps the ship from 2000 cm before the disc to 1000 cm before it, under the snap. */
	void ApproachHalfWay()
	{
		StepShipAt(FVector(-2000.0, 0.0, 0.0));
		StepShipAt(FVector(-1000.0, 0.0, 0.0));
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
		// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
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
		StandInEffect = nullptr;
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

	It("shows a launched cargo of a ship without a carrier visual as a new mesh until it lands", [this]()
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
		UseShipWithoutCarrierVisual();
		const int32 MeshesBefore = CountStaticMeshesOnGameState();
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		Visual->Refresh();
		TestEqual(TEXT("tracked meshes in flight"), Visual->GetMeshCount(), 1);
		TestEqual(TEXT("mesh components in flight"), CountStaticMeshesOnGameState(), MeshesBefore + 1);
		TestFalse(TEXT("the mesh's owner is hidden, so the mesh would not be drawn"), GameState->IsHidden());

		Shots()->Advance(ShotDurationS + 0.1f);
		Visual->Refresh();
		TestEqual(TEXT("tracked meshes after landing"), Visual->GetMeshCount(), 0);
		TestEqual(TEXT("mesh components after landing"), CountStaticMeshesOnGameState(), MeshesBefore);
	});

	It("moves the new mesh of a curved motion along the path from the gate, off the straight line half way", [this]()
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
		UseShipWithoutCarrierVisual();
		GateCargo->ShotMotion->LaunchStraightRatio = 0.3f;
		GateCargo->ShotMotion->CurveHeightRatio = 0.2f;
		TArray<UStaticMeshComponent*> MeshesBefore;
		GameState->GetComponents<UStaticMeshComponent>(MeshesBefore);
		FlyThroughGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
		Shots()->Advance(ShotDurationS * 0.5f);
		Visual->Refresh();

		TArray<UStaticMeshComponent*> MeshesAfter;
		GameState->GetComponents<UStaticMeshComponent>(MeshesAfter);
		MeshesAfter.RemoveAll([&MeshesBefore](const UStaticMeshComponent* Mesh) { return MeshesBefore.Contains(Mesh); });
		if (!TestEqual(TEXT("new meshes"), MeshesAfter.Num(), 1) || !TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
		{
			return;
		}
		const FCargoShot& Shot = Shots()->GetShots()[0];
		const FVector Target = Shots()->GetTargetLocation(Shot);
		const FVector OnStraightLine = FMath::Lerp(Shot.StartLocation, Target, 0.5);
		const FVector MeshLocation = MeshesAfter[0]->GetComponentLocation();
		TestTrue(*FString::Printf(TEXT("mesh %s is off the straight line's middle %s"), *MeshLocation.ToString(), *OnStraightLine.ToString()),
			FVector::Distance(MeshLocation, OnStraightLine) > 0.05 * FVector::Distance(Shot.StartLocation, Target));
		const FVector OnPath = CargoShotPath::Make(Shot.StartLocation, Shot.StartDirection, Target, 0.3f, 0.2f).LocationAt(0.5);
		TestTrue(*FString::Printf(TEXT("mesh %s is on the path %s"), *MeshLocation.ToString(), *OnPath.ToString()),
			MeshLocation.Equals(OnPath, 1.e-3));
	});

	Describe("ship roll", [this]()
	{
		BeforeEach([this]()
		{
			if (Ship && Gate)
			{
				Ship->SetDebugInputOverride(true, FFlightRawInput());
				UseRoll();
			}
		});

		It("advances the roll by the game delta Tick receives, so slow motion stretches it", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			CrossAlongAxis();
			Gate->Tick(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("45 deg after a 1/24 s tick"), IsModelRolledRight(45.0));
		});

		It("rolls the model RollLaps turns to the right over RollDurationS game seconds, then leaves it level", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			CrossAlongAxis();
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("45 deg after 1/24 s"), IsModelRolledRight(45.0));

			Gate->AdvanceRoll(1.f / 3.f - 1.f / 24.f);
			TickShip();
			TestTrue(TEXT("one lap after 1/3 s"), IsModelRolledRight(0.0));

			Gate->AdvanceRoll(1.f / 3.f + 1.f / 8.f);
			TickShip();
			TestTrue(TEXT("two laps and 135 deg after 19/24 s"), IsModelRolledRight(135.0));

			Gate->AdvanceRoll(0.25f);
			TickShip();
			TestTrue(TEXT("level after the roll"), ModelRotation().Equals(FQuat::Identity, 1e-4));
		});

		It("rolls to the left with RollDirection Left", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			Gate->Tuning->RollDirection = EGateRollDirection::Left;
			CrossAlongAxis();
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("45 deg to the left"), IsModelRolledRight(-45.0));
		});

		It("does not roll for a crossing against the axis or with RollLaps 0", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			CrossGate(GateLocation + FVector(1000.0, 0.0, 0.0), GateLocation - FVector(1000.0, 0.0, 0.0));
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("level after a crossing against the axis"), ModelRotation().Equals(FQuat::Identity, 1e-4));

			Gate->Tuning->RollLaps = 0;
			CrossAlongAxis();
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("level with RollLaps 0"), ModelRotation().Equals(FQuat::Identity, 1e-4));
		});

		It("ends a running handover spin and rolls instead", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			USpinHandoverMotion* Spin = NewObject<USpinHandoverMotion>(GetTransientPackage());
			Spin->SpinDurationS = 1.f;
			Spin->CargoTravel = ECargoTravel::FromSurface;
			Spin->CargoTravelDurationS = 0.5f;
			UStaticMeshComponent* SpinCargo = NewObject<UStaticMeshComponent>(Ship);
			SpinCargo->SetupAttachment(Ship->GetVisualRoot());
			SpinCargo->RegisterComponent();
			APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
			if (!TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			Ship->CargoHandoverMotion->Play(*Spin, SpinCargo, Planet);
			TestTrue(TEXT("spin playing"), Ship->CargoHandoverMotion->IsPlaying());

			CrossAlongAxis();
			TestFalse(TEXT("spin ended"), Ship->CargoHandoverMotion->IsPlaying());
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("rolled 45 deg"), IsModelRolledRight(45.0));
		});

		It("stops the roll on a ship reset", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			PossessShipAndBindGate();
			CrossAlongAxis();
			Gate->AdvanceRoll(1.f / 24.f);
			Ship->OnReset.Broadcast();
			Gate->AdvanceRoll(1.f / 24.f);
			TickShip();
			TestTrue(TEXT("level after the reset"), ModelRotation().Equals(FQuat::Identity, 1e-4));
		});
	});

	Describe("star and flash", [this]()
	{
		BeforeEach([this]()
		{
			if (Gate)
			{
				UseSnap();
				UseStarAndFlash();
				Gate->OnConstruction(Gate->GetActorTransform());
			}
		});

		It("faces the star along the gate's axis, StarRadiusShare of the opening in radius", [this]()
		{
			if (!Gate)
			{
				return;
			}
			const UStaticMeshComponent* Star = Gate->GetStar();
			TestTrue(TEXT("faces the axis"), Star->GetComponentQuat().GetUpVector().Equals(Gate->GetActorForwardVector(), 1e-4));
			const FBox Box = Star->GetStaticMesh()->GetBoundingBox();
			const double RadiusCm = 0.5 * Box.GetSize().X * Star->GetComponentScale().X;
			TestEqual(TEXT("radius"), RadiusCm, 0.9 * GateRadiusCm, 1e-3);
		});

		It("shows the star at BeginPlay for a tuning given after its construction, as a play world's copy of a level gate", [this]()
		{
			if (!Gate)
			{
				return;
			}
			AShootingGate* LateGate = World->SpawnActor<AShootingGate>(AShootingGate::StaticClass(), FTransform(GateLocation));
			TestFalse(TEXT("no star without a tuning"), LateGate->GetStar()->IsVisible());
			LateGate->Tuning = Gate->Tuning;
			LateGate->DispatchBeginPlay();
			TestTrue(TEXT("star after BeginPlay"), LateGate->GetStar()->IsVisible());
			TestEqual(TEXT("star material"), LateGate->GetStar()->GetMaterial(0)->GetBaseMaterial(), Gate->Tuning->StarMaterial->GetBaseMaterial());
		});

		It("turns the star at IdleSpinDegS with no charge", [this]()
		{
			if (!Gate)
			{
				return;
			}
			const FQuat Before = Gate->GetStar()->GetComponentQuat();
			Gate->Tick(0.5f);
			TestEqual(TEXT("turn"), StarTurnSinceDeg(Before), 0.5 * IdleSpinDegS, 1e-3);
			TestEqual(TEXT("charge"), Gate->GetCharge(), 0.f);
		});

		It("charges with the snap's approach and is full at the crossing along the axis", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			StepShipAt(FVector(-2000.0, 0.0, 0.0));
			TestEqual(TEXT("where the snap took the ship"), Gate->GetCharge(), 0.f, 1e-4f);
			StepShipAt(FVector(-1000.0, 0.0, 0.0));
			TestEqual(TEXT("half way"), Gate->GetCharge(), 0.5f, 1e-4f);
			StepShipAt(FVector(100.0, 0.0, 0.0));
			TestEqual(TEXT("crossed"), Gate->GetCharge(), 1.f, 1e-4f);
		});

		It("decays by e every ChargeDecayS game seconds after the crossing", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			ApproachHalfWay();
			StepShipAt(FVector(100.0, 0.0, 0.0));
			Gate->Tick(ChargeDecayS);
			TestEqual(TEXT("one decay time later"), Gate->GetCharge(), FMath::Exp(-1.f), 1e-4f);
		});

		It("holds the charge while the snap draws the ship in", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			ApproachHalfWay();
			Gate->Tick(ChargeDecayS);
			TestEqual(TEXT("held"), Gate->GetCharge(), 0.5f, 1e-4f);
		});

		It("decays when the snap lets go without a crossing", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			ApproachHalfWay();
			StepShipAt(FVector(-2.0 * FieldRadiusCm, 0.0, 0.0));
			Gate->Tick(ChargeDecayS);
			TestEqual(TEXT("one decay time later"), Gate->GetCharge(), 0.5f * FMath::Exp(-1.f), 1e-4f);
		});

		It("does not charge a ship the snap draws back from behind the disc", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			StepShipAt(FVector(2000.0, 0.0, 0.0));
			StepShipAt(FVector(1000.0, 0.0, 0.0));
			TestEqual(TEXT("charge"), Gate->GetCharge(), 0.f);
		});

		It("turns the star at PeakSpinDegS at full charge", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			ApproachHalfWay();
			StepShipAt(FVector(100.0, 0.0, 0.0));
			const FQuat Before = Gate->GetStar()->GetComponentQuat();
			Gate->Tick(0.001f);
			TestEqual(TEXT("turn"), StarTurnSinceDeg(Before), 0.001 * PeakSpinDegS, 0.01);
		});

		It("flashes the ring's glow from its own intensity and colour to FlashIntensityScale times and FlashWhiteShare of the way to white at full charge", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			const TArray<UMaterialInstanceDynamic*> Glows = RingGlowMaterials();
			TestTrue(TEXT("the energy and lamp glows"), Glows.Num() >= 2);
			ApproachHalfWay();
			StepShipAt(FVector(100.0, 0.0, 0.0));
			Gate->Tick(0.f);
			for (const UMaterialInstanceDynamic* Glow : Glows)
			{
				float OwnIntensity = 0.f;
				float Intensity = 0.f;
				FLinearColor OwnColor;
				FLinearColor Color;
				Glow->Parent->GetScalarParameterValue(TEXT("Intensity"), OwnIntensity);
				Glow->Parent->GetVectorParameterValue(TEXT("Color"), OwnColor);
				Glow->GetScalarParameterValue(TEXT("Intensity"), Intensity);
				Glow->GetVectorParameterValue(TEXT("Color"), Color);
				const FLinearColor ExpectedColor = FMath::Lerp(OwnColor, FLinearColor::White, FlashWhiteShare);
				TestEqual(*FString::Printf(TEXT("%s intensity"), *Glow->Parent->GetName()), Intensity, OwnIntensity * FlashIntensityScale, 1e-4f);
				TestTrue(*FString::Printf(TEXT("%s colour %s, expected %s"), *Glow->Parent->GetName(), *Color.ToString(), *ExpectedColor.ToString()), Color.Equals(ExpectedColor, 1e-4f));
			}
		});
	});

	Describe("cargo shot trail", [this]()
	{
		BeforeEach([this]()
		{
			if (GameState)
			{
				GameState->DispatchBeginPlay();
			}
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			TestNotNull(TEXT("stand-in effect"), StandInEffect);
		});

		It("gives the shot one trail with the trail colour, kept for the whole flight", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			LaunchShotAndRefresh();
			if (!TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			UNiagaraComponent* Trail = GameState->GetCargoShotVisual()->GetTrail(Shots()->GetShots()[0].OrderId.Value);
			if (TestNotNull(TEXT("trail"), Trail))
			{
				TestTrue(TEXT("trail colour"), SKKBNiagaraTest::ColorParam(Trail, CargoShotFxParams::Color).Equals(TrailColor));
				TestTrue(TEXT("hangs on the cargo's mesh"), Trail->GetAttachParent() && Trail->GetAttachParent()->IsA<UStaticMeshComponent>());
				GameState->GetCargoShotVisual()->Refresh();
				TestTrue(TEXT("same trail after another refresh"), GameState->GetCargoShotVisual()->GetTrail(Shots()->GetShots()[0].OrderId.Value) == Trail);
			}
		});

		It("destroys the trail at once when the cargo lands", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Trail = Visual->GetTrail(OrderIdValue);
			if (!TestNotNull(TEXT("trail"), Trail))
			{
				return;
			}
			Shots()->Advance(ShotDurationS + 0.1f);
			Visual->Refresh();
			TestEqual(TEXT("drawings after landing"), Visual->GetMeshCount(), 0);
			TestNull(TEXT("no trail after landing"), Visual->GetTrail(OrderIdValue));
			TestTrue(TEXT("the old trail is being destroyed"), Trail->IsBeingDestroyed());
		});

		It("gives the trail the trail colour, a solo drawing and the frame's real dilation", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			World->DeltaRealTimeSeconds = 1.f / 60.f;
			World->DeltaTimeSeconds = World->DeltaRealTimeSeconds;
			LaunchShotAndRefresh();
			UNiagaraComponent* Trail = Visual->GetTrail(Shots()->GetShots()[0].OrderId.Value);
			if (!TestNotNull(TEXT("trail"), Trail))
			{
				return;
			}
			TestTrue(TEXT("trail colour"), SKKBNiagaraTest::ColorParam(Trail, CargoShotFxParams::Color).Equals(TrailColor));
			TestTrue(TEXT("trail is solo"), Trail->GetForceSolo());
			World->GetWorldSettings()->SetTimeDilation(0.15f);
			World->DeltaTimeSeconds = 0.15f / 60.f;
			World->DeltaRealTimeSeconds = 1.f / 60.f;
			Visual->Refresh();
			TestEqual(TEXT("trail custom dilation"), Trail->GetCustomTimeDilation(), 1.f / 0.15f, 1e-3f);
			World->GetWorldSettings()->SetTimeDilation(1.f);
		});

		It("releases the trail of a cancelled shot and plays no impact", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			UNiagaraComponent* Trail = Visual->GetTrail(Shots()->GetShots()[0].OrderId.Value);
			if (!TestNotNull(TEXT("trail"), Trail))
			{
				return;
			}
			TestNotNull(TEXT("hangs on the mesh in flight"), Trail->GetAttachParent());

			Ship->OnReset.Broadcast();
			Visual->Refresh();
			TestEqual(TEXT("drawings"), Visual->GetMeshCount(), 0);
			TestNull(TEXT("detached"), Trail->GetAttachParent());
			TestFalse(TEXT("deactivated"), Trail->IsActive());
			TestEqual(TEXT("no impact"), Visual->GetImpactsPlayed(), 0);
		});

		It("plays nothing and does not crash when the motion has no effects", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			TestNull(TEXT("no trail"), Visual->GetTrail(Shots()->GetShots()[0].OrderId.Value));
			Shots()->Advance(ShotDurationS * 0.6f);
			Visual->Refresh();
			Shots()->Advance(ShotDurationS);
			Visual->Refresh();
			TestEqual(TEXT("no impact"), Visual->GetImpactsPlayed(), 0);
			TestEqual(TEXT("no launch"), Visual->GetLaunchesPlayed(), 0);
			TestEqual(TEXT("drawings"), Visual->GetMeshCount(), 0);
		});
	});

	Describe("cargo shot real time", [this]()
	{
		BeforeEach([this]()
		{
			if (GameState)
			{
				GameState->DispatchBeginPlay();
			}
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			TestNotNull(TEXT("stand-in effect"), StandInEffect);
		});

		It("runs the launch and the trail in real time with the shared user parameters", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			World->DeltaRealTimeSeconds = 1.f / 60.f;
			World->DeltaTimeSeconds = World->DeltaRealTimeSeconds;
			World->RealTimeSeconds = 10.0;
			LaunchShotAndRefresh();
			UNiagaraComponent* Launch = Visual->GetLastLaunch();
			UNiagaraComponent* Trail = Visual->GetTrail(Shots()->GetShots()[0].OrderId.Value);
			if (!TestNotNull(TEXT("launch"), Launch) || !TestNotNull(TEXT("trail"), Trail))
			{
				return;
			}
			TestTrue(TEXT("launch is solo"), Launch->GetForceSolo());
			TestTrue(TEXT("trail is solo"), Trail->GetForceSolo());
			TestEqual(TEXT("no camera: PixelScale 0"), SKKBNiagaraTest::FloatParam(Trail, CargoShotFxParams::PixelScale), 0.f, 1e-9f);
			TestTrue(TEXT("no camera: CameraLocation zero"),
				FVector(SKKBNiagaraTest::VectorParam(Trail, CargoShotFxParams::CameraLocation)).IsNearlyZero());
			TestEqual(TEXT("ViewDistanceScale 1"), SKKBNiagaraTest::FloatParam(Trail, CargoShotFxParams::ViewDistanceScale), 1.f, 1e-6f);
			TestEqual(TEXT("AgeS at creation"), SKKBNiagaraTest::FloatParam(Trail, CargoShotFxParams::AgeS), 0.f, 1e-4f);
			TestEqual(TEXT("ViewDistanceScale 1 on the launch"), SKKBNiagaraTest::FloatParam(Launch, CargoShotFxParams::ViewDistanceScale), 1.f, 1e-6f);
			TestEqual(TEXT("same custom dilation at creation"), Launch->GetCustomTimeDilation(), 1.f, 1e-4f);

			// A frame under world dilation 0.15: the real delta is 1/60 s, the game delta 0.15 / 60 s.
			World->GetWorldSettings()->SetTimeDilation(0.15f);
			World->DeltaTimeSeconds = 0.15f / 60.f;
			World->DeltaRealTimeSeconds = 1.f / 60.f;
			World->RealTimeSeconds = 10.5;
			Visual->Refresh();
			TestEqual(TEXT("launch custom dilation"), Launch->GetCustomTimeDilation(), 1.f / 0.15f, 1e-3f);
			TestEqual(TEXT("trail custom dilation"), Trail->GetCustomTimeDilation(), 1.f / 0.15f, 1e-3f);
			TestEqual(TEXT("AgeS in real seconds"), SKKBNiagaraTest::FloatParam(Trail, CargoShotFxParams::AgeS), 0.5f, 1e-3f);
			TestEqual(TEXT("AgeS on the launch"), SKKBNiagaraTest::FloatParam(Launch, CargoShotFxParams::AgeS), 0.5f, 1e-3f);
			World->GetWorldSettings()->SetTimeDilation(1.f);
		});
	});

	Describe("cargo shot impact", [this]()
	{
		BeforeEach([this]()
		{
			if (GameState)
			{
				GameState->DispatchBeginPlay();
			}
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			TestNotNull(TEXT("stand-in effect"), StandInEffect);
		});

		It("plays one impact at the planet when the cargo lands, with the colour and the radii", [this]()
		{
			APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			Planet->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			TestFalse(TEXT("impulse hidden in flight"), Planet->ImpulseShell->IsVisible());
			Shots()->Advance(ShotDurationS + 0.1f);

			TestEqual(TEXT("one impact"), Visual->GetImpactsPlayed(), 1);
			TestEqual(TEXT("drawings after landing"), Visual->GetMeshCount(), 0);
			TestFalse(TEXT("planet impulse not played"), Planet->ImpulseShell->IsVisible());
			UNiagaraComponent* Impact = Visual->GetLastImpact();
			if (TestNotNull(TEXT("impact"), Impact))
			{
				const float BodyRadiusCm = Planet->GetBodyRadiusCm();
				TestTrue(TEXT("the planet has a body radius"), BodyRadiusCm > 0.f);
				TestTrue(TEXT("owned by the planet"), Impact->GetOwner() == Planet);
				TestTrue(TEXT("at the planet"), Impact->GetComponentLocation().Equals(Planet->GetActorLocation(), 1.e-3));
				TestTrue(TEXT("impact colour"), SKKBNiagaraTest::ColorParam(Impact, CargoShotFxParams::Color).Equals(ImpactColor));
				TestEqual(TEXT("start radius is the body radius"), SKKBNiagaraTest::FloatParam(Impact, CargoShotFxParams::StartRadius), BodyRadiusCm);
				TestEqual(TEXT("radius is the fixed impact radius"), SKKBNiagaraTest::FloatParam(Impact, CargoShotFxParams::Radius), ImpactRadiusCm);
				TestTrue(TEXT("hit direction is back along the path"),
					FVector(SKKBNiagaraTest::VectorParam(Impact, CargoShotFxParams::HitDirection)).Equals(FVector(-1.0, 0.0, 0.0), 1e-3));
			}
			Visual->Refresh();
			TestEqual(TEXT("still one impact"), Visual->GetImpactsPlayed(), 1);
		});

		It("plays the impact for a dual-route shot after the round ended, with no delivery", [this]()
		{
			APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			Planet->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			PickUpGateCargo(EDestinationKind::ShipArrivalOrGateShot);
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			Visual->Refresh();
			UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
			TestEqual(TEXT("the end withdrew the order"), GameState->GetOrderBoard()->GetOrders().Num(), 0);
			Visual->Refresh();
			TestEqual(TEXT("still drawn after the end"), Visual->GetMeshCount(), 1);

			Shots()->Advance(ShotDurationS + 0.1f);
			TestEqual(TEXT("one impact"), Visual->GetImpactsPlayed(), 1);
			TestFalse(TEXT("planet impulse not played"), Planet->ImpulseShell->IsVisible());
			TestEqual(TEXT("drawings after landing"), Visual->GetMeshCount(), 0);
			TestFalse(TEXT("no delivery"), Facts.ContainsByPredicate([](const FDeliveryFact& Fact) { return Fact.Type == DeliveryTags::CargoDelivered; }));
		});

		It("plays no impact and no planet impulse for a cancelled shot", [this]()
		{
			APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, TargetPlace.SystemId, TargetPlace.PlanetId);
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			Ship->OnReset.Broadcast();
			Visual->Refresh();
			Shots()->Advance(ShotDurationS * 5.f);
			TestEqual(TEXT("no impact"), Visual->GetImpactsPlayed(), 0);
			TestFalse(TEXT("no impulse"), Planet->ImpulseShell->IsVisible());
		});

		It("plays no impact for a delivery of an order it never drew", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			FOrderId Unknown;
			Unknown.Value = 4242;
			GameState->GetDeliveryEvents()->Publish(MakeDeliveryFact(World, DeliveryTags::CargoDelivered, Ship, Unknown, GateCargo, TargetPlace));
			TestEqual(TEXT("unknown order"), Visual->GetImpactsPlayed(), 0);

			UCargoTypeDefinition* PlainCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			PlainCargo->SlotTag = DeliveryTags::CargoSlotSpecial;
			const FOrderId Id = GameState->GetOrderBoard()->Add(PlainCargo, PickupPlace,
				DeliveryTest::MakeGateShot(TargetPlace.SystemId, TargetPlace.PlanetId));
			GameState->GetOrderBoard()->TryPickup(Id, Ship);
			GameState->GetDeliveryRouter()->ReportGatePass(Ship, GateLocation, FVector::ForwardVector);
			Visual->Refresh();
			Shots()->Advance(0.f);
			TestEqual(TEXT("cargo type without a shot motion"), Visual->GetImpactsPlayed(), 0);
		});
	});

	Describe("cargo shot handover", [this]()
	{
		const FVector CarriedOffset(0.0, 0.0, 200.0);

		BeforeEach([this, CarriedOffset]()
		{
			if (GateCargo)
			{
				GateCargo->Look.RelativeOffset = CarriedOffset;
			}
		});

		It("flies on the mesh the ship carried, from where it was on the ship, and makes no second mesh", [this, CarriedOffset]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			UStaticMeshComponent* Carried = PickUpGateCargo();
			if (!TestNotNull(TEXT("carried mesh"), Carried))
			{
				return;
			}
			const int32 GameStateMeshesBefore = CountStaticMeshesOnGameState();
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			const FVector OnShip = Ship->GetVisualRoot()->GetComponentTransform().TransformPosition(CarriedOffset);
			Visual->Refresh();
			if (!TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			TestEqual(TEXT("tracked meshes"), Visual->GetMeshCount(), 1);
			TestTrue(TEXT("the same component the ship carried"), Visual->GetMesh(Shots()->GetShots()[0].OrderId.Value) == Carried);
			TestTrue(TEXT("still alive"), IsValid(Carried));
			TestNull(TEXT("no longer attached to the ship"), Carried->GetAttachParent());
			TestEqual(TEXT("no new mesh on the game state"), CountStaticMeshesOnGameState(), GameStateMeshesBefore);
			TestTrue(*FString::Printf(TEXT("at alpha 0, %s is where it was on the ship %s"), *Carried->GetComponentLocation().ToString(), *OnShip.ToString()),
				Carried->GetComponentLocation().Equals(OnShip, 1.e-3));
		});

		It("draws the shot on a mesh of its own once the ship that carried it is destroyed", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			if (!TestNotNull(TEXT("carried mesh"), PickUpGateCargo()))
			{
				return;
			}
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			Visual->Refresh();
			if (!TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			TestTrue(TEXT("destroyed the ship"), Ship->Destroy());
			Ship = nullptr;

			Visual->Refresh();
			const UStaticMeshComponent* Drawn = Visual->GetMesh(OrderIdValue);
			TestTrue(TEXT("a live mesh"), IsValid(Drawn));
			TestTrue(TEXT("owned by the game state"), Drawn && Drawn->GetOwner() == GameState);
		});

		It("plays one launch on the ship, where the cargo was, with the launch colour", [this, CarriedOffset]()
		{
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			if (!Ship || !Gate || !TestNotNull(TEXT("stand-in effect"), StandInEffect))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			if (!TestNotNull(TEXT("carried mesh"), PickUpGateCargo()))
			{
				return;
			}
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));

			TestEqual(TEXT("one launch"), Visual->GetLaunchesPlayed(), 1);
			UNiagaraComponent* Launch = Visual->GetLastLaunch();
			if (TestNotNull(TEXT("launch"), Launch))
			{
				const FVector OnShip = Ship->GetVisualRoot()->GetComponentTransform().TransformPosition(CarriedOffset);
				TestTrue(TEXT("where the cargo was on the ship"), Launch->GetComponentLocation().Equals(OnShip, 1.e-3));
				TestTrue(TEXT("launch colour"), SKKBNiagaraTest::ColorParam(Launch, CargoShotFxParams::Color).Equals(LaunchColor));
			}
			Visual->Refresh();
			TestEqual(TEXT("still one launch"), Visual->GetLaunchesPlayed(), 1);
		});

		It("plays no launch for a shot nobody hands a mesh for", [this]()
		{
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			if (!Ship || !Gate || !TestNotNull(TEXT("stand-in effect"), StandInEffect))
			{
				return;
			}
			UseStandInEffects();
			UseShipWithoutCarrierVisual();
			LaunchShotAndRefresh();
			TestEqual(TEXT("no launch"), GameState->GetCargoShotVisual()->GetLaunchesPlayed(), 0);
		});

		It("starts the ship's bubble with the cargo type's slow motion length when the ship hands the shot over", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			USlowMotionPreset* Preset = NewObject<USlowMotionPreset>(GetTransientPackage());
			Preset->TimeScale = 0.15f;
			Preset->EaseInS = 0.1f;
			Preset->HoldS = 0.3f;
			Preset->EaseOutS = 0.2f;
			GateCargo->LaunchSlowMotion = Preset;
			if (!TestNotNull(TEXT("carried mesh"), PickUpGateCargo()))
			{
				return;
			}
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			USKKBGateBubbleComponent* Bubble = Ship->GateBubble;
			if (!TestNotNull(TEXT("the ship's gate bubble component"), Bubble))
			{
				return;
			}
			TestTrue(TEXT("the hand-over starts the bubble"), Bubble->IsPlaying());
			World->DeltaRealTimeSeconds = 0.01;
			Bubble->TickComponent(0.01f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("the play frame does not advance the age"), Bubble->GetAgeS(), 0.0, 1e-9);
			while (Bubble->GetAgeS() < 0.55)
			{
				World->DeltaRealTimeSeconds = 0.01;
				Bubble->TickComponent(0.01f, LEVELTICK_All, nullptr);
			}
			TestTrue(TEXT("active before the 0.6 s slow motion ends"), Bubble->GetState().bActive);
			while (Bubble->GetAgeS() < 0.72)
			{
				World->DeltaRealTimeSeconds = 0.01;
				Bubble->TickComponent(0.01f, LEVELTICK_All, nullptr);
			}
			TestFalse(TEXT("gone after the pop of the 0.6 s slow motion"), Bubble->GetState().bActive);
		});

		It("starts at the ship's speed with LaunchEaseExponent 3 and still reaches the path's end", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			GateCargo->ShotMotion->LaunchEaseExponent = 3.f;
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			UStaticMeshComponent* Carried = PickUpGateCargo();
			if (!TestNotNull(TEXT("carried mesh"), Carried))
			{
				return;
			}
			SetShipVelocity(FVector(5000.0, 0.0, 0.0));
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			const double ShipSpeed = Ship->GetVelocity().Size();
			Visual->Refresh();
			if (!TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			const FVector Start = Carried->GetComponentLocation();
			const FVector Target = Shots()->GetTargetLocation(Shots()->GetShots()[0]);
			TestTrue(*FString::Printf(TEXT("the ship (%.0f cm/s) is slower than the flight's average"), ShipSpeed),
				ShipSpeed > 0.0 && ShipSpeed * ShotDurationS < FVector::Distance(Start, Target));

			const float StepS = 0.01f;
			Shots()->Advance(StepS);
			Visual->Refresh();
			const double Moved = FVector::Distance(Carried->GetComponentLocation(), Start);
			TestEqual(TEXT("first step's displacement is the ship's speed times the step"), Moved, ShipSpeed * StepS, 0.5);

			Shots()->Advance(ShotDurationS * 0.999f - StepS);
			Visual->Refresh();
			const double Left = FVector::Distance(Carried->GetComponentLocation(), Target);
			TestTrue(*FString::Printf(TEXT("%.1f cm from the path's end at alpha 0.999"), Left), Left < 0.01 * FVector::Distance(Start, Target));
		});

		It("leaves the ship LaunchLeadSpeedCmS faster than the ship flies", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			const float LeadSpeedCmS = 2000.f;
			GateCargo->ShotMotion->LaunchEaseExponent = 3.f;
			GateCargo->ShotMotion->LaunchLeadSpeedCmS = LeadSpeedCmS;
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			UStaticMeshComponent* Carried = PickUpGateCargo();
			if (!TestNotNull(TEXT("carried mesh"), Carried))
			{
				return;
			}
			SetShipVelocity(FVector(5000.0, 0.0, 0.0));
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			const double ShipSpeed = Ship->GetVelocity().Size();
			Visual->Refresh();
			const FVector Start = Carried->GetComponentLocation();

			const float StepS = 0.01f;
			Shots()->Advance(StepS);
			Visual->Refresh();
			TestEqual(TEXT("first step's displacement"), FVector::Distance(Carried->GetComponentLocation(), Start),
				(ShipSpeed + LeadSpeedCmS) * StepS, 0.5);
		});

		It("turns from its rotation on the ship to the path's tangent over LaunchTurnShare", [this]()
		{
			if (!Ship || !Gate)
			{
				return;
			}
			const float TurnShare = 0.5f;
			GateCargo->ShotMotion->LaunchTurnShare = TurnShare;
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			Ship->SetActorRotation(FRotator(0.0, 30.0, 0.0), ETeleportType::TeleportPhysics);
			UStaticMeshComponent* Carried = PickUpGateCargo();
			if (!TestNotNull(TEXT("carried mesh"), Carried))
			{
				return;
			}
			CrossGate(GateLocation - FVector(1000.0, 0.0, 0.0), GateLocation + FVector(1000.0, 0.0, 0.0));
			const FQuat OnShip = Ship->GetVisualRoot()->GetComponentQuat();
			Visual->Refresh();
			if (!TestEqual(TEXT("shots"), Shots()->GetShots().Num(), 1))
			{
				return;
			}
			const FVector Tangent = (Shots()->GetTargetLocation(Shots()->GetShots()[0]) - Carried->GetComponentLocation()).GetSafeNormal();
			TestTrue(TEXT("the ship's rotation differs from the tangent"), FVector::DotProduct(OnShip.GetForwardVector(), Tangent) < 0.99);
			TestTrue(TEXT("at alpha 0 it keeps the rotation it had on the ship"), Carried->GetComponentQuat().Equals(OnShip, 1.e-4));

			Shots()->Advance(ShotDurationS * TurnShare);
			Visual->Refresh();
			TestTrue(*FString::Printf(TEXT("at alpha %.1f, forward %s is the tangent %s"), TurnShare, *Carried->GetForwardVector().ToString(), *Tangent.ToString()),
				Carried->GetForwardVector().Equals(Tangent, 1.e-4));
		});
	});

	Describe("cargo shot capture", [this]()
	{
		BeforeEach([this]()
		{
			if (GameState)
			{
				GameState->DispatchBeginPlay();
			}
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			TestNotNull(TEXT("stand-in effect"), StandInEffect);
		});

		It("turns the shot's timing into remaining real seconds, closing, ring angle and fade-in", [this]()
		{
			using namespace SKKBCargoShotCapture;
			TestEqual(TEXT("1.2 game s at 0.15 dilation"), static_cast<float>(RemainingRealS(1.2, 0.15)), 8.f, 1e-4f);
			TestEqual(TEXT("1.2 game s at 1"), static_cast<float>(RemainingRealS(1.2, 1.0)), 1.2f, 1e-5f);
			TestEqual(TEXT("none left"), static_cast<float>(RemainingRealS(0.0, 0.15)), 0.f, 1e-9f);
			TestEqual(TEXT("past arrival"), static_cast<float>(RemainingRealS(-0.1, 0.15)), 0.f, 1e-9f);
			TestEqual(TEXT("dilation 0 counts as 1"), static_cast<float>(RemainingRealS(0.5, 0.0)), 0.5f, 1e-6f);
			TestEqual(TEXT("closing 0.2 s out"), static_cast<float>(ClosingAt(0.2, 0.2)), 0.f, 1e-6f);
			TestEqual(TEXT("closing 0.1 s out"), static_cast<float>(ClosingAt(0.1, 0.2)), 0.5f, 1e-6f);
			TestEqual(TEXT("closing 0.05 s out"), static_cast<float>(ClosingAt(0.05, 0.2)), 0.75f, 1e-6f);
			TestEqual(TEXT("closing at arrival"), static_cast<float>(ClosingAt(0.0, 0.2)), 1.f, 1e-6f);
			TestEqual(TEXT("closing 0.3 s out"), static_cast<float>(ClosingAt(0.3, 0.2)), 0.f, 1e-6f);
			TestEqual(TEXT("no closing window"), static_cast<float>(ClosingAt(0.3, 0.0)), 1.f, 1e-6f);
			TestEqual(TEXT("1 s at progress 0"), static_cast<float>(RingAngleAt(0.0, 0.0, 1.0)), 30.f, 1e-5f);
			TestEqual(TEXT("1 s at progress 1"), static_cast<float>(RingAngleAt(0.0, 1.0, 1.0)), 120.f, 1e-5f);
			TestEqual(TEXT("1 s at progress 0.5"), static_cast<float>(RingAngleAt(0.0, 0.5, 1.0)), 75.f, 1e-5f);
			TestEqual(TEXT("0.5 s at 0 then 0.5 s at 1"), static_cast<float>(RingAngleAt(RingAngleAt(0.0, 0.0, 0.5), 1.0, 0.5)), 75.f, 1e-5f);
			TestEqual(TEXT("fade-in at 0"), static_cast<float>(FadeInAt(0.0, 0.6)), 0.f, 1e-6f);
			TestEqual(TEXT("fade-in at 0.3"), static_cast<float>(FadeInAt(0.3, 0.6)), 0.5f, 1e-6f);
			TestEqual(TEXT("fade-in at 1.0"), static_cast<float>(FadeInAt(1.0, 0.6)), 1.f, 1e-6f);
			TestEqual(TEXT("no fade-in window"), static_cast<float>(FadeInAt(0.0, 0.0)), 1.f, 1e-6f);
		});

		It("creates one capture on the planet root with the planet radii, progress, hit direction, colour and fade-in", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Capture = Visual->GetCapture(OrderIdValue);
			if (!TestNotNull(TEXT("capture"), Capture))
			{
				return;
			}
			TestTrue(TEXT("attached to the planet root"), Capture->GetAttachParent() == Planet->GetRootComponent());
			TestTrue(TEXT("owned by the planet"), Capture->GetOwner() == Planet);
			TestTrue(TEXT("the planet has a body radius"), Planet->GetBodyRadiusCm() > 0.f);
			TestEqual(TEXT("body radius"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::BodyRadius), Planet->GetBodyRadiusCm(), 1e-3f);
			TestEqual(TEXT("capture radius"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::CaptureRadius), Planet->GetCaptureRadius(), 1e-3f);
			TestEqual(TEXT("progress"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::Progress), Shots()->GetShots()[0].GetAlpha(), 1e-4f);
			TestTrue(TEXT("hit direction is back along the path"),
				FVector(SKKBNiagaraTest::VectorParam(Capture, CargoShotFxParams::HitDirection)).Equals(FVector(-1.0, 0.0, 0.0), 1e-3));
			TestTrue(TEXT("capture colour"), SKKBNiagaraTest::ColorParam(Capture, CargoShotFxParams::Color).Equals(CaptureColor));
			TestEqual(TEXT("fade-in"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::FadeIn), 0.6f, 1e-5f);
		});

		It("turns the lock ring by the frame's real seconds and reads the remaining time in real seconds under dilation", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			World->DeltaRealTimeSeconds = 0.5f;
			World->DeltaTimeSeconds = 0.f;
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Capture = Visual->GetCapture(OrderIdValue);
			if (!TestNotNull(TEXT("capture"), Capture))
			{
				return;
			}
			const double Progress = SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::Progress);
			const double StepDeg = 0.5 * (30.0 + 90.0 * Progress);
			TestEqual(TEXT("ring angle after one refresh"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::RingAngle), static_cast<float>(StepDeg), 1e-3f);
			Visual->Refresh();
			TestEqual(TEXT("ring angle after two refreshes"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::RingAngle), static_cast<float>(2.0 * StepDeg), 1e-3f);

			World->GetWorldSettings()->SetTimeDilation(0.15f);
			World->DeltaTimeSeconds = 0.15f / 60.f;
			World->DeltaRealTimeSeconds = 1.f / 60.f;
			Shots()->Advance(0.9f);
			Visual->Refresh();
			TestEqual(TEXT("remaining real seconds with 0.1 game s at 0.15 dilation"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::RemainingS), static_cast<float>(0.1 / 0.15), 1e-3f);
			TestEqual(TEXT("closing 0 before the last 0.20 s real"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::Closing), 0.f, 1e-4f);
			Shots()->Advance(0.085f);
			Visual->Refresh();
			TestEqual(TEXT("remaining real seconds with 0.015 game s left"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::RemainingS), static_cast<float>(0.015 / 0.15), 1e-3f);
			TestEqual(TEXT("closing half way"), SKKBNiagaraTest::FloatParam(Capture, CargoShotFxParams::Closing), 0.5f, 1e-3f);
			World->GetWorldSettings()->SetTimeDilation(1.f);
		});

		It("gives two simultaneous shots their own capture and keeps the same component across refreshes", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			FOrderId FirstOrder;
			FirstOrder.Value = 9001;
			FOrderId SecondOrder;
			SecondOrder.Value = 9002;
			Shots()->Launch(FirstOrder, Ship, GateCargo, GateLocation - FVector(1000.0, 0.0, 0.0), FVector::ForwardVector, TargetPlace);
			Shots()->Launch(SecondOrder, Ship, GateCargo, GateLocation - FVector(1000.0, 0.0, 0.0), FVector::ForwardVector, TargetPlace);
			Visual->Refresh();
			UNiagaraComponent* First = Visual->GetCapture(FirstOrder.Value);
			UNiagaraComponent* Second = Visual->GetCapture(SecondOrder.Value);
			if (!TestNotNull(TEXT("first capture"), First) || !TestNotNull(TEXT("second capture"), Second))
			{
				return;
			}
			TestTrue(TEXT("one capture per shot"), First != Second);
			TestEqual(TEXT("two drawings"), Visual->GetMeshCount(), 2);
			Visual->Refresh();
			TestTrue(TEXT("same first capture after another refresh"), Visual->GetCapture(FirstOrder.Value) == First);
			TestTrue(TEXT("same second capture after another refresh"), Visual->GetCapture(SecondOrder.Value) == Second);
		});

		It("skips the capture without a body radius or without a target planet, with no crash", [this]()
		{
			if (!Ship || !Gate || !StandInEffect)
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			TestNull(TEXT("no capture without a body radius"), Visual->GetCapture(Shots()->GetShots()[0].OrderId.Value));
			TestEqual(TEXT("still drawn"), Visual->GetMeshCount(), 1);

			FDeliveryPlaceRef Missing = TargetPlace;
			Missing.PlanetId = TEXT("planet-missing");
			FOrderId LostOrder;
			LostOrder.Value = 9003;
			Shots()->Launch(LostOrder, Ship, GateCargo, GateLocation, FVector::ForwardVector, Missing);
			Visual->Refresh();
			TestNull(TEXT("no capture without a target planet"), Visual->GetCapture(LostOrder.Value));
			TestEqual(TEXT("both drawn"), Visual->GetMeshCount(), 2);
		});

		It("destroys the capture at once on a cancelled shot and plays no impact", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Capture = Visual->GetCapture(OrderIdValue);
			if (!TestNotNull(TEXT("capture"), Capture))
			{
				return;
			}
			Ship->OnReset.Broadcast();
			Visual->Refresh();
			TestEqual(TEXT("drawings after cancel"), Visual->GetMeshCount(), 0);
			TestNull(TEXT("no capture after cancel"), Visual->GetCapture(OrderIdValue));
			TestTrue(TEXT("the capture is being destroyed"), Capture->IsBeingDestroyed());
			TestEqual(TEXT("no impact"), Visual->GetImpactsPlayed(), 0);
		});

		It("destroys the capture at once when the cargo lands and plays one impact", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Capture = Visual->GetCapture(OrderIdValue);
			if (!TestNotNull(TEXT("capture"), Capture))
			{
				return;
			}
			Shots()->Advance(ShotDurationS + 0.1f);
			TestNull(TEXT("no capture after landing"), Visual->GetCapture(OrderIdValue));
			TestTrue(TEXT("the capture is being destroyed"), Capture->IsBeingDestroyed());
			TestEqual(TEXT("one impact"), Visual->GetImpactsPlayed(), 1);
		});

		It("destroys the capture on EndPlay", [this]()
		{
			APlanet* Planet = GivePlanetABody();
			if (!Ship || !Gate || !StandInEffect || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			UseStandInEffects();
			UCargoShotVisualComponent* Visual = GameState->GetCargoShotVisual();
			LaunchShotAndRefresh();
			const int32 OrderIdValue = Shots()->GetShots()[0].OrderId.Value;
			UNiagaraComponent* Capture = Visual->GetCapture(OrderIdValue);
			if (!TestNotNull(TEXT("capture"), Capture))
			{
				return;
			}
			static_cast<UActorComponent*>(Visual)->EndPlay(EEndPlayReason::Quit);
			TestTrue(TEXT("the capture is being destroyed"), Capture->IsBeingDestroyed());
			TestEqual(TEXT("drawings after EndPlay"), Visual->GetMeshCount(), 0);
		});
	});

	Describe("cargo shot assets", [this]()
	{
		It("has DA_CargoShotMotion set up with the launch, the trail and the impact and non-neutral numbers", [this]()
		{
			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion"));
			if (!TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestNotNull(TEXT("LaunchEffect"), Motion->LaunchEffect.Get());
			TestNotNull(TEXT("TrailEffect"), Motion->TrailEffect.Get());
			TestNotNull(TEXT("ImpactEffect"), Motion->ImpactEffect.Get());
			TestTrue(TEXT("ImpactRadiusCm > 0"), Motion->ImpactRadiusCm > 0.f);
			TestTrue(TEXT("LaunchStraightRatio > 0"), Motion->LaunchStraightRatio > 0.f);
			TestTrue(TEXT("CurveHeightRatio > 0"), Motion->CurveHeightRatio > 0.f);
		});

		It("points the launch and the bubble sparkles at the gate shot systems", [this]()
		{
			const FNiagaraTypeDefinition Colour = FNiagaraTypeDefinition::GetColorDef();
			const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
			const FNiagaraTypeDefinition Vec3 = FNiagaraTypeDefinition::GetVec3Def();
			const UNiagaraSystem* Launch = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/GateShot/NS_GateShotLaunch.NS_GateShotLaunch"));
			const UNiagaraSystem* Sparkle = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/GateShot/NS_GateBubbleSparkle.NS_GateBubbleSparkle"));
			if (!TestNotNull(TEXT("NS_GateShotLaunch"), Launch) || !TestNotNull(TEXT("NS_GateBubbleSparkle"), Sparkle))
			{
				return;
			}
			TestTrue(TEXT("launch exposes User.Color"), SKKBNiagaraTest::Exposes(Launch, Colour, CargoShotFxParams::Color));
			TestTrue(TEXT("launch exposes User.CameraLocation"), SKKBNiagaraTest::Exposes(Launch, Vec3, CargoShotFxParams::CameraLocation));
			TestTrue(TEXT("launch exposes User.PixelScale"), SKKBNiagaraTest::Exposes(Launch, Float, CargoShotFxParams::PixelScale));
			TestTrue(TEXT("launch exposes User.AgeS"), SKKBNiagaraTest::Exposes(Launch, Float, CargoShotFxParams::AgeS));
			TestTrue(TEXT("launch exposes User.ViewDistanceScale"), SKKBNiagaraTest::Exposes(Launch, Float, CargoShotFxParams::ViewDistanceScale));
			TestTrue(TEXT("sparkles expose User.AgeS"), SKKBNiagaraTest::Exposes(Sparkle, Float, SKKBGateBubbleParams::SparkleAgeS));
			TestTrue(TEXT("sparkles expose User.RadiusCm"), SKKBNiagaraTest::Exposes(Sparkle, Float, SKKBGateBubbleParams::SparkleRadiusCm));
			TestTrue(TEXT("sparkles expose User.PopStartS"), SKKBNiagaraTest::Exposes(Sparkle, Float, SKKBGateBubbleParams::SparklePopStartS));

			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion"));
			if (!TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestTrue(TEXT("LaunchEffect is NS_GateShotLaunch"), Motion->LaunchEffect == Launch);
			TestTrue(TEXT("Bubble.SparkleEffect is NS_GateBubbleSparkle"), Motion->Bubble.SparkleEffect == Sparkle);
			TestEqual(TEXT("LaunchHullRim"), Motion->LaunchHullRim, 0.4f, 1e-6f);
		});

		It("points the trail at the gate shot trail system", [this]()
		{
			const FNiagaraTypeDefinition Colour = FNiagaraTypeDefinition::GetColorDef();
			const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
			const FNiagaraTypeDefinition Vec3 = FNiagaraTypeDefinition::GetVec3Def();
			const UNiagaraSystem* Trail = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/GateShot/NS_GateShotTrail.NS_GateShotTrail"));
			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion"));
			if (!TestNotNull(TEXT("NS_GateShotTrail"), Trail) || !TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestTrue(TEXT("trail exposes User.Color"), SKKBNiagaraTest::Exposes(Trail, Colour, CargoShotFxParams::Color));
			TestTrue(TEXT("trail exposes User.CameraLocation"), SKKBNiagaraTest::Exposes(Trail, Vec3, CargoShotFxParams::CameraLocation));
			TestTrue(TEXT("trail exposes User.PixelScale"), SKKBNiagaraTest::Exposes(Trail, Float, CargoShotFxParams::PixelScale));
			TestTrue(TEXT("trail exposes User.AgeS"), SKKBNiagaraTest::Exposes(Trail, Float, CargoShotFxParams::AgeS));
			TestTrue(TEXT("TrailEffect is NS_GateShotTrail"), Motion->TrailEffect == Trail);
			TestTrue(TEXT("TrailColor is white at 1.6"), Motion->TrailColor.Equals(FLinearColor(1.6f, 1.6f, 1.6f, 1.f)));
		});

		It("points the capture at the gate shot capture system", [this]()
		{
			const FNiagaraTypeDefinition Colour = FNiagaraTypeDefinition::GetColorDef();
			const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
			const FNiagaraTypeDefinition Vec3 = FNiagaraTypeDefinition::GetVec3Def();
			const UNiagaraSystem* Capture = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/GateShot/NS_GateShotCapture.NS_GateShotCapture"));
			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion"));
			if (!TestNotNull(TEXT("NS_GateShotCapture"), Capture) || !TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestTrue(TEXT("capture exposes User.Color"), SKKBNiagaraTest::Exposes(Capture, Colour, CargoShotFxParams::Color));
			TestTrue(TEXT("capture exposes User.BodyRadius"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::BodyRadius));
			TestTrue(TEXT("capture exposes User.CaptureRadius"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::CaptureRadius));
			TestTrue(TEXT("capture exposes User.Progress"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::Progress));
			TestTrue(TEXT("capture exposes User.Closing"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::Closing));
			TestTrue(TEXT("capture exposes User.RemainingS"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::RemainingS));
			TestTrue(TEXT("capture exposes User.RingAngle"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::RingAngle));
			TestTrue(TEXT("capture exposes User.HitDirection"), SKKBNiagaraTest::Exposes(Capture, Vec3, CargoShotFxParams::HitDirection));
			TestTrue(TEXT("capture exposes User.FadeIn"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::FadeIn));
			TestTrue(TEXT("capture exposes User.PlanetFade"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::PlanetFade));
			TestTrue(TEXT("capture exposes User.CameraLocation"), SKKBNiagaraTest::Exposes(Capture, Vec3, CargoShotFxParams::CameraLocation));
			TestTrue(TEXT("capture exposes User.PixelScale"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::PixelScale));
			TestTrue(TEXT("capture exposes User.AgeS"), SKKBNiagaraTest::Exposes(Capture, Float, CargoShotFxParams::AgeS));
			TestTrue(TEXT("CaptureEffect is NS_GateShotCapture"), Motion->CaptureEffect == Capture);
			TestTrue(TEXT("CaptureColor is #ffbf33"), Motion->CaptureColor.Equals(FLinearColor(1.f, 0.520996f, 0.033105f, 1.f), 1e-5f));
			TestEqual(TEXT("CaptureClosingS"), Motion->CaptureClosingS, 0.2f, 1e-6f);
		});

		It("points the impact at the gate shot contact system", [this]()
		{
			const FNiagaraTypeDefinition Colour = FNiagaraTypeDefinition::GetColorDef();
			const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
			const FNiagaraTypeDefinition Vec3 = FNiagaraTypeDefinition::GetVec3Def();
			const UNiagaraSystem* Contact = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/GateShot/NS_GateShotContact.NS_GateShotContact"));
			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion"));
			if (!TestNotNull(TEXT("NS_GateShotContact"), Contact) || !TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestTrue(TEXT("contact exposes User.Color"), SKKBNiagaraTest::Exposes(Contact, Colour, CargoShotFxParams::Color));
			TestTrue(TEXT("contact exposes User.StartRadius"), SKKBNiagaraTest::Exposes(Contact, Float, CargoShotFxParams::StartRadius));
			TestTrue(TEXT("contact exposes User.Radius"), SKKBNiagaraTest::Exposes(Contact, Float, CargoShotFxParams::Radius));
			TestTrue(TEXT("contact exposes User.HitDirection"), SKKBNiagaraTest::Exposes(Contact, Vec3, CargoShotFxParams::HitDirection));
			TestTrue(TEXT("contact exposes User.CameraLocation"), SKKBNiagaraTest::Exposes(Contact, Vec3, CargoShotFxParams::CameraLocation));
			TestTrue(TEXT("contact exposes User.PixelScale"), SKKBNiagaraTest::Exposes(Contact, Float, CargoShotFxParams::PixelScale));
			TestTrue(TEXT("contact exposes User.PlanetFade"), SKKBNiagaraTest::Exposes(Contact, Float, CargoShotFxParams::PlanetFade));
			TestTrue(TEXT("ImpactEffect is NS_GateShotContact"), Motion->ImpactEffect == Contact);
			TestTrue(TEXT("ImpactColor is #4dffa0"), Motion->ImpactColor.Equals(FLinearColor(0.074214f, 1.f, 0.351533f, 1.f), 1e-4f));
			TestEqual(TEXT("ImpactRadiusCm"), Motion->ImpactRadiusCm, 85000.f, 1e-3f);
		});
	});
}

#endif
