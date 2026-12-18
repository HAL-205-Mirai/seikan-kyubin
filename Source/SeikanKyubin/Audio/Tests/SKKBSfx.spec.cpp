#include "Misc/AutomationTest.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"

#include "Audio/SKKBHudSfx.h"
#include "Audio/SKKBRoundSfxComponent.h"
#include "Audio/SKKBSfx.h"
#include "Audio/SKKBShipSfxComponent.h"
#include "Audio/Tests/SKKBSfxProfileTestGuard.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoRing.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/DeliverySite.h"
#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "Engine/World.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "Flight/Game/SKKBGameState.h"
#include "FlightControlParams.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DataValidation.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "SeparatorFog/SeparatorFogAreaActor.h"
#include "Ship/SKKBShipPawn.h"
#include "Sound/SoundWave.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"
#include "World/WorldBoundaryActor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSfxSpec, "SKKB.Sfx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBSfxProfileTestGuard> Guard;
	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	AActor* RoundHolder = nullptr;
	UDeliveryEventsComponent* Events = nullptr;
	UGameRoundClockComponent* Clock = nullptr;
	DeliveryTest::FRound Round;
	USKKBRoundSfxComponent* RoundSfx = nullptr;
	UCargoTypeDefinition* CargoType = nullptr;
	TArray<FName> Ids;
	FDelegateHandle RequestedHandle;
	IConsoleVariable* BootToStart = nullptr;
	int32 BootToStartBefore = 0;

	void SpawnShip(bool bWithScoreComponent = true)
	{
		Ship = SKKBScoreTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		if (!bWithScoreComponent && Ship->GetScoreComponent())
		{
			Ship->GetScoreComponent()->DestroyComponent();
		}
		Ship->DispatchBeginPlay();
		if (bWithScoreComponent && Ship->GetScoreComponent())
		{
			Ship->GetScoreComponent()->SetTuningForTest(SKKBScoreTest::MakeTestTuning(Ship));
		}
	}

	void SpawnRound()
	{
		RoundHolder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		Events = DeliveryTest::AddComponent<UDeliveryEventsComponent>(*RoundHolder);
		Clock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*RoundHolder);
		RoundSfx = DeliveryTest::AddComponent<USKKBRoundSfxComponent>(*RoundHolder);
		RoundHolder->DispatchBeginPlay();
	}

	FSKKBCargoTypeSfx& AddTypeEntry(const FGameplayTag& Type)
	{
		return Guard->Profile->CargoTypes.Add(Type);
	}

	static FSKKBRulePhase MakePhase(bool bArming, bool bWarning, float WarningLeft01, bool bFailed)
	{
		FSKKBRulePhase Phase;
		Phase.bArming = bArming;
		Phase.bWarning = bWarning;
		Phase.WarningLeft01 = WarningLeft01;
		Phase.bFailed = bFailed;
		return Phase;
	}

	/** One carry tick of cargo of Type with the given rule phase. */
	void StepCarry(const FSKKBRulePhase& Phase, float DeltaTime, const FGameplayTag& Type = DeliveryTags::CargoTypeFrozen, bool bInView = true)
	{
		FSKKBCarryInput Input;
		Input.bInGameplayView = bInView;
		Input.CargoType = Type;
		Input.Phase = Phase;
		RoundSfx->StepCarryForTest(Input, DeltaTime);
	}

	int32 CountId(const TCHAR* Id) const
	{
		return Ids.FilterByPredicate([Id](const FName& Requested) { return Requested == FName(Id); }).Num();
	}

	void Fact(const FGameplayTag& Type)
	{
		Events->Publish(MakeDeliveryFact(World, Type, nullptr, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA"))));
	}

	void Contact(AActor* Other, float SpeedMs, bool bNewImpact = true)
	{
		FFlightContactEvent Event = SKKBScoreTest::MakeContact(Other);
		Event.ImpactSpeedMs = SpeedMs;
		Event.bNewImpact = bNewImpact;
		Ship->OnContact.Broadcast(Event);
	}

	void ScoreEvent(ESKKBScoreEventKind Kind, float MultAfter, int32 Chain = 1)
	{
		Ship->GetScoreComponent()->OnScoreEvent.Broadcast(Kind, 100.f, 0.0, MultAfter, Chain);
	}

	float MultMax() const
	{
		return Ship->GetScoreComponent()->GetSnapshot().MultMax;
	}

	/** EndPlay can run inside garbage collection, where a synchronous load asserts: count the loads Teardown starts while the profile is not in memory. */
	static int32 CountSyncLoadsWithProfileNotLoaded(TFunctionRef<void()> Teardown)
	{
		TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NotLoaded(GetMutableDefault<UThemePaletteSettings>()->SfxProfile,
			TSoftObjectPtr<USKKBSfxProfile>(FSoftObjectPath(TEXT("/Game/SKKBSfxSpec/NotLoaded.NotLoaded"))));
		int32 Loads = 0;
		const FDelegateHandle Handle = FCoreDelegates::OnSyncLoadPackage.AddLambda([&Loads](const FString&) { ++Loads; });
		Teardown();
		FCoreDelegates::OnSyncLoadPackage.Remove(Handle);
		return Loads;
	}

	void ExpectIds(const TCHAR* What, const TArray<FString>& Expected)
	{
		TArray<FString> Actual;
		for (const FName Id : Ids)
		{
			Actual.Add(Id.ToString());
		}
		TestTrue(FString::Printf(TEXT("%s: expected [%s] got [%s]"), What, *FString::Join(Expected, TEXT(",")),
			*FString::Join(Actual, TEXT(","))), Actual == Expected);
		Ids.Reset();
	}

	USoundWave* MakeWave(bool bLooping)
	{
		USoundWave* Wave = NewObject<USoundWave>(GetTransientPackage());
		Wave->bLooping = bLooping;
		return Wave;
	}

	USKKBShipSfxComponent* Sfx() const
	{
		return Ship ? Ship->FindComponentByClass<USKKBShipSfxComponent>() : nullptr;
	}

	static FSKKBShipLoopInput ViewInput()
	{
		FSKKBShipLoopInput Input;
		Input.bInGameplayView = true;
		return Input;
	}

	static FSKKBShipStateInput StateInput(float Energy01 = 0.5f, float SpeedShare = 0.f,
		ESKKBExpresswayRide Ride = ESKKBExpresswayRide::Free, ESKKBExpresswayFlow Flow = ESKKBExpresswayFlow::None, bool bHoldFull = false)
	{
		FSKKBShipStateInput Input;
		Input.bInGameplayView = true;
		Input.Energy01 = Energy01;
		Input.SpeedShare = SpeedShare;
		Input.Ride = Ride;
		Input.Flow = Flow;
		Input.bHoldFull = bHoldFull;
		return Input;
	}

	/** A gate at Location facing +X with transient tuning; no boost, no roll. */
	AShootingGate* SpawnGate(const FVector& Location, float OpeningRadiusCm = 100.f, float FieldRadiusCm = 0.f)
	{
		AShootingGate* Gate = World->SpawnActor<AShootingGate>(AShootingGate::StaticClass(), FTransform(Location));
		if (TestNotNull(TEXT("gate"), Gate))
		{
			Gate->Tuning = NewObject<UShootingGateTuning>(GetTransientPackage());
			Gate->Tuning->OpeningRadiusCm = OpeningRadiusCm;
			Gate->Tuning->FieldRadiusCm = FieldRadiusCm;
		}
		return Gate;
	}

	void MoveShip(const FVector& Location)
	{
		Ship->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}

	/** A round holder with the shot component, so the round sounds bind the shot events. */
	void SpawnRoundWithShots()
	{
		RoundHolder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		Events = DeliveryTest::AddComponent<UDeliveryEventsComponent>(*RoundHolder);
		Clock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*RoundHolder);
		DeliveryTest::AddComponent<UCargoShotComponent>(*RoundHolder);
		RoundSfx = DeliveryTest::AddComponent<USKKBRoundSfxComponent>(*RoundHolder);
		RoundHolder->DispatchBeginPlay();
	}

	UCargoShotComponent* Shots() const
	{
		return RoundHolder ? RoundHolder->FindComponentByClass<UCargoShotComponent>() : nullptr;
	}

	void PublishDelivered(EDestinationKind Method)
	{
		FDeliveryFact Delivered = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, nullptr, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")));
		Delivered.DeliveryMethod = Method;
		Events->Publish(Delivered);
	}

	FCargoShot MakeShot() const
	{
		FCargoShot Shot;
		Shot.CargoType = CargoType;
		return Shot;
	}

	UCargoTypeDefinition* MakeCargoType(const FGameplayTag& TypeId) const
	{
		UCargoTypeDefinition* Type = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Type->TypeId = TypeId;
		return Type;
	}

	/** A planet 50 m ahead of the ship, for cargo that flies to a surface. */
	APlanet* SpawnHandoverPlanet()
	{
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		const FVector ShipLocation = Ship->GetVisualRoot()->GetComponentLocation();
		return SKKBScoreTest::SpawnScoreTestPlanet(World, ShipLocation + FVector(5000.0, 0.0, 0.0), 400.f);
	}

	UStaticMeshComponent* MakeCargoMesh() const
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Ship);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetupAttachment(Ship->GetVisualRoot());
		Mesh->RegisterComponent();
		return Mesh;
	}

	void PublishShipArrival(const UCargoTypeDefinition* Type)
	{
		FDeliveryFact Delivered = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, Ship, FOrderId(), Type, DeliveryTest::MakePlace(TEXT("PlanetA")));
		Delivered.DeliveryMethod = EDestinationKind::ShipArrival;
		Events->Publish(Delivered);
	}

	static FSKKBRoundInput GuideRound(const TCHAR* PlanetId)
	{
		FSKKBRoundInput Input = WaitingRound();
		DestinationGuide::FStop Stop;
		Stop.Place = DeliveryTest::MakePlace(PlanetId);
		Input.GuideTargetStop = Stop;
		return Input;
	}

	void StepStates(const FSKKBShipStateInput& Input)
	{
		Sfx()->StepStatesForTest(Input);
	}

	static FSKKBRoundInput WaitingRound(float RoundDurationS = 180.f)
	{
		FSKKBRoundInput Input;
		Input.bInGameplayView = true;
		Input.bHasClock = true;
		Input.TimeLeftS = RoundDurationS;
		Input.RoundDurationS = RoundDurationS;
		return Input;
	}

	static FSKKBRoundInput IntroRound(float IntroLeftS)
	{
		FSKKBRoundInput Input = WaitingRound();
		Input.bIntroPlaying = true;
		Input.IntroLeftS = IntroLeftS;
		return Input;
	}

	static FSKKBRoundInput PlayingRound(float TimeLeftS, float RoundDurationS = 180.f)
	{
		FSKKBRoundInput Input = WaitingRound(RoundDurationS);
		Input.bInPlay = true;
		Input.bRunning = true;
		Input.TimeLeftS = TimeLeftS;
		return Input;
	}

	void StepRound(const FSKKBRoundInput& Input)
	{
		RoundSfx->StepRoundForTest(Input);
	}

	/** Gives every loop slot of the profile a looping sound. */
	void FillLoopSlots()
	{
		FSKKBShipSfx& ShipSlots = Guard->Profile->Ship;
		for (FSKKBSfxLoop* Slot : {&ShipSlots.EngineLoop, &ShipSlots.WindLoop, &ShipSlots.AfterburnerLoop, &ShipSlots.DriftLoop,
				 &ShipSlots.BrakeLoop, &Guard->Profile->Contact.SlideLoop,
					 &Guard->Profile->Score.ComboLowLoop, &Guard->Profile->Expressway.RideLoop,
						 &Guard->Profile->Contact.BoundaryWarningLoop, &Guard->Profile->Cargo.AbsorbLoop})
		{
			Slot->Sound = MakeWave(true);
		}
	}

	/** Spawns a game state with a flow director that WillRun, and returns the director. */
	AViewFlowDirector* SpawnRunningFlow()
	{
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>();
		World->SetGameState(GameState);
		BootToStart->Set(1, ECVF_SetByCode);
		AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>();
		UViewFlowAsset* Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		FViewFlowView& Main = Asset->Views.AddDefaulted_GetRef();
		Main.Id = TEXT("main");
		FViewFlowView& Gameplay = Asset->Views.AddDefaulted_GetRef();
		Gameplay.Id = TEXT("gameplay");
		Director->Flow = Asset;
		return Director;
	}

END_DEFINE_SPEC(FSKKBSfxSpec)

void FSKKBSfxSpec::Define()
{
	BeforeEach([this]()
	{
		SKKBSfx::ResetWarnedIdsForTest();
		Guard = MakeUnique<FSKKBSfxProfileTestGuard>();
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		BootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		BootToStartBefore = BootToStart ? BootToStart->GetInt() : 0;
		World = SKKBScoreTest::CreateWorld();
		TestNotNull(TEXT("test world"), World);
		SKKBScoreTest::InitializeActorsForPlay(World);
		Ids.Reset();
		RequestedHandle = SKKBSfx::OnRequested().AddLambda([this](FName Id) { Ids.Add(Id); });
	});

	AfterEach([this]()
	{
		SKKBSfx::OnRequested().Remove(RequestedHandle);
		if (BootToStart)
		{
			BootToStart->Set(BootToStartBefore, ECVF_SetByCode);
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		RoundHolder = nullptr;
		Events = nullptr;
		Clock = nullptr;
		Round = {};
		RoundSfx = nullptr;
		CargoType = nullptr;
		Guard.Reset();
	});

	Describe("ship events", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("requests the afterburner sounds", [this]()
		{
			Ship->OnAfterburnerChanged.Broadcast(true);
			Ship->OnAfterburnerChanged.Broadcast(false);
			ExpectIds(TEXT("afterburner"), {TEXT("Ship.AfterburnerOn"), TEXT("Ship.AfterburnerOff")});
		});

		It("requests a sound when a drift starts, none when it ends", [this]()
		{
			Ship->OnDriftChanged.Broadcast(true);
			Ship->OnDriftChanged.Broadcast(false);
			ExpectIds(TEXT("drift"), {TEXT("Ship.DriftStart")});
		});

		It("requests the drift boost", [this]()
		{
			Ship->OnDriftBoost.Broadcast(1);
			ExpectIds(TEXT("boost"), {TEXT("Ship.DriftBoost")});
		});

		It("requests the reset", [this]()
		{
			Ship->OnReset.Broadcast();
			ExpectIds(TEXT("reset"), {TEXT("Ship.Reset")});
		});
	});

	Describe("contact", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("requests a planet impact and a light impact for a slow planet hit", [this]()
		{
			Contact(SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 100.f), 10.f);
			ExpectIds(TEXT("slow planet"), {TEXT("Contact.PlanetImpact"), TEXT("Contact.ImpactLight")});
		});

		It("requests a planet impact and a heavy impact for a fast star hit", [this]()
		{
			Contact(SKKBScoreTest::SpawnScoreTestStar(World, FVector::ZeroVector, 100.f), 80.f);
			ExpectIds(TEXT("fast star"), {TEXT("Contact.PlanetImpact"), TEXT("Contact.ImpactHeavy")});
		});

		It("calls an impact at the heavy speed heavy", [this]()
		{
			Contact(World->SpawnActor<AActor>(), USKKBSfxProfile::Get().Contact.HeavyImpactSpeedMs);
			ExpectIds(TEXT("at the limit"), {TEXT("Contact.ImpactHeavy")});
		});

		It("requests no planet impact for another actor", [this]()
		{
			Contact(World->SpawnActor<AActor>(), 10.f);
			ExpectIds(TEXT("other actor"), {TEXT("Contact.ImpactLight")});
		});

		It("requests nothing for a contact that continues", [this]()
		{
			Contact(SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 100.f), 80.f, false);
			ExpectIds(TEXT("slide"), {});
		});
	});

	Describe("score events", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("requests the sound of each kind, then the tick", [this]()
		{
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.f);
			ScoreEvent(ESKKBScoreEventKind::SharpTurn, 1.f);
			ScoreEvent(ESKKBScoreEventKind::Drift, 1.f);
			ScoreEvent(ESKKBScoreEventKind::Delivery, 1.f);
			ExpectIds(TEXT("kinds"), {TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Ship.SharpTurn"), TEXT("Score.Tick"),
				TEXT("Score.DriftTick"), TEXT("Score.Tick"), TEXT("Score.Delivery"), TEXT("Score.Tick")});
		});

		It("requests a multiplier rise on the second event, not on the first", [this]()
		{
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.25f);
			ExpectIds(TEXT("first"), {TEXT("Score.NearMiss"), TEXT("Score.Tick")});
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.5f);
			ExpectIds(TEXT("second"), {TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Score.MultiplierUp")});
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.5f);
			ExpectIds(TEXT("no change"), {TEXT("Score.NearMiss"), TEXT("Score.Tick")});
		});

		It("requests the maximum once until the combo ends", [this]()
		{
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.f);
			ScoreEvent(ESKKBScoreEventKind::NearMiss, MultMax());
			ExpectIds(TEXT("reached"), {TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Score.NearMiss"), TEXT("Score.Tick"),
				TEXT("Score.MultiplierUp"), TEXT("Score.MultiplierMax")});
			ScoreEvent(ESKKBScoreEventKind::NearMiss, MultMax());
			ExpectIds(TEXT("held"), {TEXT("Score.NearMiss"), TEXT("Score.Tick")});

			Ship->GetScoreComponent()->OnScoreSettled.Broadcast(ESKKBSettleKind::Auto, 100.0);
			Ids.Reset();
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.f);
			ScoreEvent(ESKKBScoreEventKind::NearMiss, MultMax());
			ExpectIds(TEXT("again"), {TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Score.NearMiss"), TEXT("Score.Tick"),
				TEXT("Score.MultiplierUp"), TEXT("Score.MultiplierMax")});
		});

		It("requests the sound of each settle kind", [this]()
		{
			USKKBScoreComponent* Score = Ship->GetScoreComponent();
			Score->OnScoreSettled.Broadcast(ESKKBSettleKind::Auto, 1.0);
			Score->OnScoreSettled.Broadcast(ESKKBSettleKind::Interrupt, 1.0);
			Score->OnScoreSettled.Broadcast(ESKKBSettleKind::MatchEnd, 1.0);
			ExpectIds(TEXT("settles"), {TEXT("Score.Payout"), TEXT("Score.Interrupted"), TEXT("Score.MatchEnd")});
		});

		It("forgets the multiplier on a settle and on a score reset", [this]()
		{
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.5f);
			Ship->GetScoreComponent()->OnScoreSettled.Broadcast(ESKKBSettleKind::Auto, 1.0);
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.25f);
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.5f);
			Ship->GetScoreComponent()->OnScoreReset.Broadcast();
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.25f);
			ExpectIds(TEXT("forgotten"), {TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Score.Payout"), TEXT("Score.NearMiss"),
				TEXT("Score.Tick"), TEXT("Score.NearMiss"), TEXT("Score.Tick"), TEXT("Score.MultiplierUp"), TEXT("Score.NearMiss"),
				TEXT("Score.Tick")});
		});

		It("forgets the multiplier when the ship resets", [this]()
		{
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.5f);
			Ship->OnReset.Broadcast();
			Ids.Reset();
			ScoreEvent(ESKKBScoreEventKind::NearMiss, 1.25f);
			ExpectIds(TEXT("after reset"), {TEXT("Score.NearMiss"), TEXT("Score.Tick")});
		});
	});

	Describe("round events", [this]()
	{
		BeforeEach([this]() { SpawnRound(); });

		It("skips only the initial offer cue even when a gameplay offer follows in the same frame", [this]()
		{
			FDeliveryFact Offer = MakeDeliveryFact(World, DeliveryTags::OrderOffered, nullptr, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")));
			Offer.bInitialRoundOffer = true;
			Events->Publish(Offer);
			ExpectIds(TEXT("initial offer"), {});
			Fact(DeliveryTags::OrderOffered);
			ExpectIds(TEXT("gameplay offer"), {TEXT("Order.Offered")});
		});

		It("requests the sound of each delivery fact", [this]()
		{
			Fact(DeliveryTags::OrderOffered);
			Fact(DeliveryTags::OrderCompleted);
			Fact(DeliveryTags::OrderRuleFailed);
			Fact(DeliveryTags::OrderWithdrawn);
			Fact(DeliveryTags::CargoPickedUp);
			Fact(DeliveryTags::CargoDelivered);
			Fact(DeliveryTags::CargoDropped);
			ExpectIds(TEXT("facts"), {TEXT("Order.Offered"), TEXT("Order.Completed"), TEXT("Order.RuleFailed"),
				TEXT("Order.Withdrawn"), TEXT("Cargo.Pickup"), TEXT("Cargo.Delivered"), TEXT("Cargo.Dropped")});
		});

		It("ignores a fact it has no sound for", [this]()
		{
			Fact(DeliveryTags::CargoLaunched);
			Fact(DeliveryTags::CargoTypeFrozen);
			ExpectIds(TEXT("ignored"), {});
		});

		It("requests the round end", [this]()
		{
			Clock->OnRoundEnded.Broadcast();
			ExpectIds(TEXT("round end"), {TEXT("Round.End")});
		});
	});

	It("follows handover flight state and suppresses suction while rising", [this]()
	{
		SpawnShip();
		FSKKBShipLoopInput Input = ViewInput();
		Input.bRising = Input.bAbsorbing = true;
		Sfx()->StepLoopsForTest(Input);
		Sfx()->StepLoopsForTest(Input);
		TestEqual(TEXT("one pickup"), CountId(TEXT("Handover.PickupSpinLoop on")), 1);
		TestEqual(TEXT("no double suction"), CountId(TEXT("Cargo.AbsorbLoop on")), 0);
		Input.bRising = false;
		Input.bToSurface = true;
		Sfx()->StepLoopsForTest(Input);
		TestEqual(TEXT("mounted"), CountId(TEXT("Handover.PickupSpinLoop off")), 1);
		TestEqual(TEXT("one delivery"), CountId(TEXT("Handover.DeliverySpinLoop on")), 1);
		Input.bInGameplayView = false;
		Sfx()->StepLoopsForTest(Input);
		TestEqual(TEXT("off outside gameplay"), CountId(TEXT("Handover.DeliverySpinLoop off")), 1);
	});

	It("combines slot pitch with clamped drift semitones", [this]()
	{
		FSKKBShipSfx ShipSounds;
		TestEqual(TEXT("neutral"), ShipSounds.DriftBoost.PlaybackPitch(1.f), 1.f);
		ShipSounds.DriftBoost.Pitch = 0.f;
		TestEqual(TEXT("invalid"), ShipSounds.DriftBoost.PlaybackPitch(0.8f), 0.8f);
		ShipSounds.DriftBoost.Pitch = 0.5f;
		TestEqual(TEXT("stacked"), ShipSounds.DriftBoost.PlaybackPitch(2.f), 1.f);
		const float Expected[] = {1.f, 1.f, 1.05946f, 1.12246f, 1.12246f};
		for (int32 Level = 0; Level <= 4; ++Level)
		{
			TestTrue(TEXT("boost"), FMath::IsNearlyEqual(ShipSounds.BoostPitch(Level), Expected[Level], 0.00001f));
		}
	});

	Describe("cargo type facts", [this]()
	{
		BeforeEach([this]()
		{
			SpawnRound();
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
		});

		It("requests the type's sound alone when the type has one in the slot", [this]()
		{
			FSKKBCargoTypeSfx& Frozen = AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Frozen.Pickup.Sound = MakeWave(false);
			Frozen.Delivered.Sound = MakeWave(false);
			Fact(DeliveryTags::CargoPickedUp);
			Fact(DeliveryTags::CargoDelivered);
			ExpectIds(TEXT("type slots"), {TEXT("CargoType.Frozen.Pickup"), TEXT("CargoType.Frozen.Delivered")});
		});

		It("plays seed growth only on progress and replaces the last growth with bloom", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeNormal);
			FSKKBRulePhase Phase;
			Phase.SeedCount = 1;
			StepCarry(Phase, 0.1f);
			ExpectIds(TEXT("sample"), {TEXT("CargoType.Frozen.CarryLoop on")});
			Phase.SeedCount++;
			StepCarry(Phase, 0.1f);
			StepCarry(Phase, 0.1f);
			Phase.SeedCount++;
			Phase.bSeedReady = true;
			StepCarry(Phase, 0.1f);
			StepCarry(Phase, 0.1f);
			ExpectIds(TEXT("progress"), {TEXT("Cargo.SeedGrow"), TEXT("Cargo.SeedFullGrown")});
		});

		It("follows motion arrivals and cancels pending pickup on drop or reset", [this]()
		{
			SpawnShip();
			auto* Motion = Ship->FindComponentByClass<UCargoHandoverMotionComponent>();
			if (!TestNotNull(TEXT("handover"), Motion))
			{
				return;
			}
			APlanet* Planet = World->SpawnActor<APlanet>(FVector(100, 200, 300), FRotator::ZeroRotator);
			if (!TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			auto* Spin = NewObject<USpinHandoverMotion>();
			const auto Publish = [this](FGameplayTag Event)
			{
				Events->Publish(MakeDeliveryFact(World, Event, Ship, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA"))));
			};
			Ids.Reset();
			Spin->CargoTravel = ECargoTravel::FromSurface;
			Publish(DeliveryTags::CargoPickedUp);
			ExpectIds(TEXT("wait for hold"), {});
			Motion->OnCargoLeft.Broadcast(*Spin, FVector::ZeroVector, Planet);
			Motion->OnCargoArrived.Broadcast(*Spin, FVector::ZeroVector, Planet, FVector::UpVector, {}, CargoType->TypeId);
			ExpectIds(TEXT("mount"), {TEXT("Handover.PickupPopOut"), TEXT("Handover.PickupMount"), TEXT("Cargo.Pickup")});
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.42f;
			Spin->CargoTravel = ECargoTravel::ToSurface;
			Publish(DeliveryTags::CargoDelivered);
			Motion->OnCargoLeft.Broadcast(*Spin, FVector::ZeroVector, Planet);
			Motion->OnCargoArrived.Broadcast(*Spin, FVector::ZeroVector, Planet, FVector::UpVector, {}, CargoType->TypeId);
			ExpectIds(TEXT("contact"), {TEXT("Handover.DeliveryRelease"), TEXT("Handover.DeliveryContact")});
			RoundSfx->AdvanceCargoForTest(0.42f);
			ExpectIds(TEXT("delivered"), {TEXT("Cargo.Delivered")});
			Publish(DeliveryTags::CargoPickedUp);
			Publish(DeliveryTags::CargoDropped);
			RoundSfx->AdvanceCargoForTest(1.f);
			ExpectIds(TEXT("dropped"), {TEXT("Cargo.Dropped")});
			Publish(DeliveryTags::CargoPickedUp);
			Ship->OnReset.Broadcast();
			RoundSfx->AdvanceCargoForTest(1.f);
			TestEqual(TEXT("reset"), CountId(TEXT("Cargo.Pickup")), 0);
		});

		It("plays a queued delivery at the next tick when no handover motion runs", [this]()
		{
			SpawnShip();
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.42f;
			FDeliveryFact Delivered = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, Ship, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")));
			Delivered.DeliveryMethod = EDestinationKind::ShipArrival;
			Events->Publish(Delivered);
			ExpectIds(TEXT("waits for the motion"), {});
			RoundSfx->AdvanceCargoForTest(0.f);
			ExpectIds(TEXT("waits for the contact delay"), {});
			RoundSfx->AdvanceCargoForTest(0.42f);
			ExpectIds(TEXT("delivered"), {TEXT("Cargo.Delivered")});
		});

		It("keeps one queued delivery for each cargo on its way to the surface", [this]()
		{
			SpawnShip();
			auto* Motion = Ship->FindComponentByClass<UCargoHandoverMotionComponent>();
			APlanet* Planet = Motion ? SpawnHandoverPlanet() : nullptr;
			if (!TestNotNull(TEXT("handover"), Motion) || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.42f;
			PublishShipArrival(CargoType);
			PublishShipArrival(CargoType);
			Motion->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), MakeCargoMesh(), Planet, CargoType->TypeId);
			Motion->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), MakeCargoMesh(), Planet, CargoType->TypeId);
			TestEqual(TEXT("one flying and one spinning"), Motion->PendingSurfaceCount(CargoType->TypeId), 2);
			RoundSfx->AdvanceCargoForTest(0.f);
			TestEqual(TEXT("no delivery while both are pending"), CountId(TEXT("Cargo.Delivered")), 0);
			for (int32 Step = 0; Step < 40 && Motion->IsPlaying(); ++Step)
			{
				Motion->Advance(0.1f);
				RoundSfx->AdvanceCargoForTest(0.f);
			}
			RoundSfx->AdvanceCargoForTest(1.f);
			TestEqual(TEXT("two releases"), CountId(TEXT("Handover.DeliveryRelease")), 2);
			TestEqual(TEXT("two contacts"), CountId(TEXT("Handover.DeliveryContact")), 2);
			TestEqual(TEXT("two deliveries"), CountId(TEXT("Cargo.Delivered")), 2);
		});

		It("pairs each landing with its own cargo type when a later cargo lands first", [this]()
		{
			SpawnShip();
			auto* Motion = Ship->FindComponentByClass<UCargoHandoverMotionComponent>();
			APlanet* Planet = Motion ? SpawnHandoverPlanet() : nullptr;
			if (!TestNotNull(TEXT("handover"), Motion) || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			const UCargoTypeDefinition* Express = MakeCargoType(DeliveryTags::CargoTypeExpress);
			AddTypeEntry(DeliveryTags::CargoTypeFrozen).Delivered.Sound = MakeWave(false);
			AddTypeEntry(DeliveryTags::CargoTypeExpress).Delivered.Sound = MakeWave(false);
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.f;
			USpinHandoverMotion* Slow = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			Slow->CargoTravelDurationS = 3.f;
			PublishShipArrival(CargoType);
			PublishShipArrival(Express);
			Motion->Play(*Slow, MakeCargoMesh(), Planet, CargoType->TypeId);
			Motion->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), MakeCargoMesh(), Planet, Express->TypeId);
			Motion->EndSpin();
			Ids.Reset();
			Motion->Advance(1.f);
			RoundSfx->AdvanceCargoForTest(0.f);
			TestEqual(TEXT("the fast cargo is delivered"), CountId(TEXT("CargoType.Express.Delivered")), 1);
			TestEqual(TEXT("the slow cargo still flies"), CountId(TEXT("CargoType.Frozen.Delivered")), 0);
			Motion->Advance(3.f);
			RoundSfx->AdvanceCargoForTest(0.f);
			TestEqual(TEXT("the slow cargo at its landing"), CountId(TEXT("CargoType.Frozen.Delivered")), 1);
			TestEqual(TEXT("the fast cargo once"), CountId(TEXT("CargoType.Express.Delivered")), 1);
		});

		It("delivers a cargo that never flies while another type is on its way", [this]()
		{
			SpawnShip();
			auto* Motion = Ship->FindComponentByClass<UCargoHandoverMotionComponent>();
			APlanet* Planet = Motion ? SpawnHandoverPlanet() : nullptr;
			if (!TestNotNull(TEXT("handover"), Motion) || !TestNotNull(TEXT("planet"), Planet))
			{
				return;
			}
			const UCargoTypeDefinition* Express = MakeCargoType(DeliveryTags::CargoTypeExpress);
			AddTypeEntry(DeliveryTags::CargoTypeFrozen).Delivered.Sound = MakeWave(false);
			AddTypeEntry(DeliveryTags::CargoTypeExpress).Delivered.Sound = MakeWave(false);
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.f;
			PublishShipArrival(Express);
			PublishShipArrival(CargoType);
			Motion->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), MakeCargoMesh(), Planet, Express->TypeId);
			Ids.Reset();
			RoundSfx->AdvanceCargoForTest(0.f);
			TestEqual(TEXT("the cargo without a flight"), CountId(TEXT("CargoType.Frozen.Delivered")), 1);
			TestEqual(TEXT("not the flying cargo"), CountId(TEXT("CargoType.Express.Delivered")), 0);
			for (int32 Step = 0; Step < 40 && Motion->IsPlaying(); ++Step)
			{
				Motion->Advance(0.1f);
				RoundSfx->AdvanceCargoForTest(0.f);
			}
			TestEqual(TEXT("the flying cargo at its landing"), CountId(TEXT("CargoType.Express.Delivered")), 1);
			TestEqual(TEXT("the cargo without a flight once"), CountId(TEXT("CargoType.Frozen.Delivered")), 1);
		});

		It("hears no seed full grown cue from a looping wave", [this]()
		{
			Guard->Profile->Cargo.SeedFullGrown.Sound = MakeWave(true);
			AddTypeEntry(DeliveryTags::CargoTypeNormal);
			TestFalse(TEXT("looping"), Guard->Profile->HasSeedFullGrownCue(DeliveryTags::CargoTypeFrozen));
		});

		It("hears the seed full grown cue only when the carried type resolves to an entry", [this]()
		{
			Guard->Profile->Cargo.SeedFullGrown.Sound = MakeWave(false);
			TestFalse(TEXT("no entry"), Guard->Profile->HasSeedFullGrownCue(DeliveryTags::CargoTypeFrozen));
			AddTypeEntry(DeliveryTags::CargoTypeNormal);
			TestTrue(TEXT("shared entry"), Guard->Profile->HasSeedFullGrownCue(DeliveryTags::CargoTypeFrozen));
			TestFalse(TEXT("no cargo type"), Guard->Profile->HasSeedFullGrownCue(FGameplayTag()));
			Guard->Profile->Cargo.SeedFullGrown.Sound = nullptr;
			TestFalse(TEXT("empty slot"), Guard->Profile->HasSeedFullGrownCue(DeliveryTags::CargoTypeFrozen));
		});

		It("inherits missing slots from Normal while keeping the real cargo id", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeNormal).Pickup.Sound = MakeWave(false);
			Fact(DeliveryTags::CargoPickedUp);
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Fact(DeliveryTags::CargoPickedUp);
			ExpectIds(TEXT("shared pickup"), {TEXT("CargoType.Frozen.Pickup"), TEXT("CargoType.Frozen.Pickup")});
		});

		It("requests the general sound when the type's slot is empty", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Fact(DeliveryTags::CargoPickedUp);
			Fact(DeliveryTags::CargoDelivered);
			ExpectIds(TEXT("empty slots"), {TEXT("Cargo.Pickup"), TEXT("Cargo.Delivered")});
		});

		It("requests the general sound when the type has no entry", [this]()
		{
			Fact(DeliveryTags::CargoPickedUp);
			Fact(DeliveryTags::CargoDelivered);
			ExpectIds(TEXT("no entry"), {TEXT("Cargo.Pickup"), TEXT("Cargo.Delivered")});
		});

		It("requests the general sound when the fact has no cargo type", [this]()
		{
			FSKKBCargoTypeSfx& Frozen = AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Frozen.Pickup.Sound = MakeWave(false);
			CargoType = nullptr;
			Fact(DeliveryTags::CargoPickedUp);
			Fact(DeliveryTags::CargoDelivered);
			ExpectIds(TEXT("null type"), {TEXT("Cargo.Pickup"), TEXT("Cargo.Delivered")});
		});

		It("requests the type's failure and the general rule failure for a type with an entry", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Fact(DeliveryTags::OrderRuleFailed);
			ExpectIds(TEXT("failed"), {TEXT("CargoType.Frozen.Failed"), TEXT("Order.RuleFailed")});
		});

		It("requests only the general rule failure for a type without an entry", [this]()
		{
			Fact(DeliveryTags::OrderRuleFailed);
			ExpectIds(TEXT("failed"), {TEXT("Order.RuleFailed")});
		});
	});

	Describe("rule phases", [this]()
	{
		It("maps the min speed rule through arming, below, above and failed", [this]()
		{
			UMinSpeedRule* Rule = NewObject<UMinSpeedRule>(GetTransientPackage());
			Rule->MinSpeedMs = 75.f;
			Rule->ArmDelaySeconds = 3.f;
			Rule->GraceSeconds = 5.f;
			Rule->Begin();
			FSKKBRulePhase Phase = SKKBCarryRules::FromMinSpeed(*Rule);
			TestTrue(TEXT("arming"), Phase.bArming && !Phase.bWarning && !Phase.bFailed);
			Rule->Sample(60.f, 3.f);
			Phase = SKKBCarryRules::FromMinSpeed(*Rule);
			TestTrue(TEXT("below"), !Phase.bArming && Phase.bWarning && !Phase.bFailed);
			TestEqual(TEXT("full grace"), Phase.WarningLeft01, 1.f);
			Rule->Sample(60.f, 2.5f);
			TestEqual(TEXT("half grace"), SKKBCarryRules::FromMinSpeed(*Rule).WarningLeft01, 0.5f);
			Rule->Sample(80.f, 0.1f);
			Phase = SKKBCarryRules::FromMinSpeed(*Rule);
			TestTrue(TEXT("above"), !Phase.bArming && !Phase.bWarning && !Phase.bFailed);
			Rule->Sample(60.f, 5.f);
			Phase = SKKBCarryRules::FromMinSpeed(*Rule);
			TestTrue(TEXT("failed"), !Phase.bWarning && Phase.bFailed);
			TestEqual(TEXT("nothing left"), Phase.WarningLeft01, 0.f);
		});

		It("maps the time limit rule through arming, the lead window and failed", [this]()
		{
			UTimeLimitRule* Rule = NewObject<UTimeLimitRule>(GetTransientPackage());
			Rule->LimitSeconds = 30.f;
			Rule->ArmDelaySeconds = 3.f;
			Rule->Begin();
			FSKKBRulePhase Phase = SKKBCarryRules::FromTimeLimit(*Rule, 10.f);
			TestTrue(TEXT("arming"), Phase.bArming && !Phase.bWarning && !Phase.bFailed);
			Rule->Sample(0.f, 3.f);
			Phase = SKKBCarryRules::FromTimeLimit(*Rule, 10.f);
			TestTrue(TEXT("counting, outside the lead"), !Phase.bArming && !Phase.bWarning);
			Rule->Sample(0.f, 19.f);
			TestFalse(TEXT("11 s left"), SKKBCarryRules::FromTimeLimit(*Rule, 10.f).bWarning);
			Rule->Sample(0.f, 1.f);
			Phase = SKKBCarryRules::FromTimeLimit(*Rule, 10.f);
			TestTrue(TEXT("10 s left"), Phase.bWarning && !Phase.bFailed);
			TestEqual(TEXT("lead just begun"), Phase.WarningLeft01, 1.f);
			Rule->Sample(0.f, 5.f);
			TestEqual(TEXT("half the lead"), SKKBCarryRules::FromTimeLimit(*Rule, 10.f).WarningLeft01, 0.5f);
			Rule->Sample(0.f, 5.f);
			Phase = SKKBCarryRules::FromTimeLimit(*Rule, 10.f);
			TestTrue(TEXT("failed"), Phase.bFailed && !Phase.bWarning);
			TestFalse(TEXT("a zero lead never warns"), SKKBCarryRules::FromTimeLimit(*Rule, 0.f).bWarning);
		});

		It("maps the no contact rule through arming and failed, and never warns", [this]()
		{
			UNoContactRule* Rule = NewObject<UNoContactRule>(GetTransientPackage());
			Rule->ArmDelaySeconds = 3.f;
			Rule->Begin();
			FSKKBRulePhase Phase = SKKBCarryRules::FromNoContact(*Rule);
			TestTrue(TEXT("arming"), Phase.bArming && !Phase.bFailed);
			Rule->NotifyContact();
			TestFalse(TEXT("a contact while arming does not fail"), SKKBCarryRules::FromNoContact(*Rule).bFailed);
			Rule->Sample(0.f, 3.f);
			Phase = SKKBCarryRules::FromNoContact(*Rule);
			TestTrue(TEXT("armed"), !Phase.bArming && !Phase.bFailed);
			Rule->NotifyContact();
			Phase = SKKBCarryRules::FromNoContact(*Rule);
			TestTrue(TEXT("failed"), Phase.bFailed && !Phase.bArming);
			TestFalse(TEXT("never warns"), Phase.bWarning);
		});

		It("maps no rule to the all-false phase", [this]()
		{
			const FSKKBRulePhase Phase = SKKBCarryRules::FromRule(nullptr, 10.f);
			TestTrue(TEXT("all false"), !Phase.bArming && !Phase.bWarning && !Phase.bFailed && Phase.WarningLeft01 == 0.f);
		});

		It("maps the seed rule to its count and readiness", [this]()
		{
			USeedRule* Rule = NewObject<USeedRule>(GetTransientPackage());
			Rule->RequiredCargoCount = 2;
			Rule->Begin();
			Rule->NotifyCargoReceived();
			FSKKBRulePhase Phase = SKKBCarryRules::FromRule(Rule, 10.f);
			TestEqual(TEXT("one seed"), Phase.SeedCount, 1);
			TestFalse(TEXT("growing"), Phase.bSeedReady);
			Rule->NotifyCargoReceived();
			Phase = SKKBCarryRules::FromRule(Rule, 10.f);
			TestEqual(TEXT("two seeds"), Phase.SeedCount, 2);
			TestTrue(TEXT("grown"), Phase.bSeedReady);
		});
	});

	Describe("rule sounds", [this]()
	{
		BeforeEach([this]()
		{
			SpawnRound();
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
		});

		It("makes no request from the first sample but the carry loop", [this]()
		{
			StepCarry(MakePhase(true, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("first sample"), {TEXT("CargoType.Frozen.CarryLoop on")});
		});

		It("adds food and express cues to failure and stops the leak on removal", [this]()
		{
			CargoType->TypeId = DeliveryTags::CargoTypeFood;
			Fact(DeliveryTags::OrderRuleFailed);
			StepCarry(MakePhase(false, false, 0.f, true), 0.f, DeliveryTags::CargoTypeFood);
			StepCarry(MakePhase(false, false, 0.f, true), 0.f, DeliveryTags::CargoTypeFood);
			StepCarry({}, 0.f, FGameplayTag());
			CargoType->TypeId = DeliveryTags::CargoTypeExpress;
			Fact(DeliveryTags::OrderRuleFailed);
			ExpectIds(TEXT("special"), {TEXT("Order.RuleFailed"), TEXT("Cargo.FoodSpill"), TEXT("Cargo.FoodLeakLoop on"),
				TEXT("Cargo.FoodLeakLoop off"), TEXT("Order.RuleFailed"), TEXT("Cargo.ExpressExpired")});
		});

		It("inherits every Normal sound for an empty Seed entry", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeSeed);
			FSKKBCargoTypeSfx& Normal = AddTypeEntry(DeliveryTags::CargoTypeNormal);
			Normal.Pickup.Sound = MakeWave(false);
			Normal.CarryLoop.Sound = MakeWave(true);
			Normal.RuleArmed.Sound = MakeWave(false);
			Normal.WarningStart.Sound = MakeWave(false);
			Normal.WarningTick.Sound = MakeWave(false);
			Normal.WarningClear.Sound = MakeWave(false);
			Normal.Failed.Sound = MakeWave(false);
			Normal.Delivered.Sound = MakeWave(false);
			Normal.Launched.Sound = MakeWave(false);
			Normal.ShotFlightLoop.Sound = MakeWave(true);
			Normal.ShotHit.Sound = MakeWave(false);
			Normal.ShotMissed.Sound = MakeWave(false);
			const auto Seed = Guard->Profile->ResolveCargoSounds(DeliveryTags::CargoTypeSeed);
			TestTrue(TEXT("all twelve"), Seed.IsSet() && FSKKBCargoTypeSfx::StaticStruct()->CompareScriptStruct(&Normal, &Seed.GetValue(), 0));
		});

		It("requests the armed sound when arming ends, once", [this]()
		{
			StepCarry(MakePhase(true, false, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(true, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("still arming"), {});
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("armed"), {TEXT("CargoType.Frozen.RuleArmed")});
		});

		It("does not request a warning start for a cargo first seen in its warning", [this]()
		{
			StepCarry(MakePhase(false, true, 1.f, false), 0.1f);
			ExpectIds(TEXT("first sample"), {TEXT("CargoType.Frozen.CarryLoop on"), TEXT("Cargo.FrozenFrostLoop on")});
		});

		It("requests the warning start on the edge, then ticks at the interval of the time left", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, true, 1.f, false), 0.25f);
			ExpectIds(TEXT("start"), {TEXT("Cargo.FrozenFrostLoop on"), TEXT("CargoType.Frozen.WarningStart")});
			StepCarry(MakePhase(false, true, 1.f, false), 0.5f);
			ExpectIds(TEXT("half of the long interval"), {});
			StepCarry(MakePhase(false, true, 1.f, false), 0.5f);
			ExpectIds(TEXT("first tick after 1 s"), {TEXT("CargoType.Frozen.WarningTick")});
		});

		It("shortens the tick interval as the time left shrinks", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, true, 1.f, false), 0.f);
			Ids.Reset();
			StepCarry(MakePhase(false, true, 0.f, false), 1.f);
			StepCarry(MakePhase(false, true, 0.f, false), 0.25f);
			StepCarry(MakePhase(false, true, 0.f, false), 0.25f);
			TestEqual(TEXT("one tick at 1 s, then one every 0.25 s"), CountId(TEXT("CargoType.Frozen.WarningTick")), 3);
			Ids.Reset();
			StepCarry(MakePhase(false, true, 0.f, false), 0.125f);
			ExpectIds(TEXT("not yet"), {});
		});

		It("requests the clear sound when the warning ends while still carried", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, true, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("cleared"), {TEXT("Cargo.FrozenFrostLoop off"), TEXT("CargoType.Frozen.WarningClear")});
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("once"), {});
		});

		It("stops the ticks and the carry loop on a failure and requests no clear", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, true, 0.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, false, 0.f, true), 0.1f);
			ExpectIds(TEXT("failed"), {TEXT("CargoType.Frozen.CarryLoop off"), TEXT("Cargo.FrozenFrostLoop off")});
			StepCarry(MakePhase(false, false, 0.f, true), 5.f);
			ExpectIds(TEXT("silent after"), {});
		});

		It("requests no rule sound and no loop for a type without an entry", [this]()
		{
			StepCarry(MakePhase(true, false, 1.f, false), 0.1f, DeliveryTags::CargoTypeExpress);
			StepCarry(MakePhase(false, true, 1.f, false), 0.1f, DeliveryTags::CargoTypeExpress);
			StepCarry(MakePhase(false, true, 1.f, false), 5.f, DeliveryTags::CargoTypeExpress);
			ExpectIds(TEXT("no entry"), {});
		});

		It("restarts the first-sample rule when another cargo type is carried", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeExpress);
			StepCarry(MakePhase(true, false, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f, DeliveryTags::CargoTypeExpress);
			ExpectIds(TEXT("switch"), {TEXT("CargoType.Frozen.CarryLoop off"), TEXT("CargoType.Express.CarryLoop on")});
		});
	});

	Describe("carry loop", [this]()
	{
		BeforeEach([this]()
		{
			SpawnRound();
			AddTypeEntry(DeliveryTags::CargoTypeFrozen).CarryLoop.Sound = MakeWave(true);
		});

		It("is on while the cargo is carried, also with an empty slot", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeExpress);
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f, DeliveryTags::CargoTypeExpress);
			ExpectIds(TEXT("on"), {TEXT("CargoType.Frozen.CarryLoop on"), TEXT("CargoType.Frozen.CarryLoop off"), TEXT("CargoType.Express.CarryLoop on")});
			TestTrue(TEXT("voice on"), RoundSfx->GetCarryVoiceForTest().bOn);
			TestNull(TEXT("an empty slot has no component"), RoundSfx->GetCarryVoiceForTest().Component.Get());
		});

		It("goes off at the delivery, when no cargo is carried", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f, FGameplayTag());
			ExpectIds(TEXT("delivered"), {TEXT("CargoType.Frozen.CarryLoop off")});
			TestFalse(TEXT("voice off"), RoundSfx->GetCarryVoiceForTest().bOn);
		});

		It("goes off outside the gameplay view and back on in it", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Ids.Reset();
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f, DeliveryTags::CargoTypeFrozen, false);
			ExpectIds(TEXT("left the view"), {TEXT("CargoType.Frozen.CarryLoop off")});
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("back"), {TEXT("CargoType.Frozen.CarryLoop on")});
		});

		It("is turned off with the slot it started with when the profile entry is gone", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Guard->Profile->CargoTypes.Empty();
			Ids.Reset();
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			ExpectIds(TEXT("entry gone"), {TEXT("CargoType.Frozen.CarryLoop off")});
			TestNull(TEXT("component released"), RoundSfx->GetCarryVoiceForTest().Component.Get());
		});

		It("goes off when the owner ends play", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Ids.Reset();
			RoundHolder->Destroy();
			ExpectIds(TEXT("end play"), {TEXT("CargoType.Frozen.CarryLoop off")});
		});

		It("goes off at the end of play without loading the SFX profile", [this]()
		{
			StepCarry(MakePhase(false, false, 1.f, false), 0.1f);
			Ids.Reset();
			TestEqual(TEXT("sync loads"), CountSyncLoadsWithProfileNotLoaded([this]() { RoundHolder->Destroy(); }), 0);
			ExpectIds(TEXT("end play"), {TEXT("CargoType.Frozen.CarryLoop off")});
		});
	});

	Describe("carried order", [this]()
	{
		It("requests the Frozen sounds from pickup through the warning to the failure", [this]()
		{
			RoundHolder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
			Events = DeliveryTest::AddComponent<UDeliveryEventsComponent>(*RoundHolder);
			UOrderBoardComponent* Board = DeliveryTest::AddComponent<UOrderBoardComponent>(*RoundHolder);
			UOrderRuleComponent* Rules = DeliveryTest::AddComponent<UOrderRuleComponent>(*RoundHolder);
			RoundSfx = DeliveryTest::AddComponent<USKKBRoundSfxComponent>(*RoundHolder);
			RoundHolder->DispatchBeginPlay();

			FSKKBCargoTypeSfx& Frozen = AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Frozen.Pickup.Sound = MakeWave(false);
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
			UMinSpeedRule* Template = NewObject<UMinSpeedRule>(CargoType);
			Template->MinSpeedMs = 75.f;
			Template->ArmDelaySeconds = 3.f;
			Template->GraceSeconds = 5.f;
			CargoType->RuleTemplate = Template;

			APawn* CarrierShip = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("carrier"), CarrierShip))
			{
				return;
			}
			CarrierShip->GetMovementComponent()->Velocity = FVector(6000.0, 0.0, 0.0);

			const FOrderId Id = Board->Add(CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
			TestTrue(TEXT("picked up"), Board->TryPickup(Id, CarrierShip));
			for (int32 Step = 0; Step < 40; ++Step)
			{
				Rules->Advance(0.25f);
				RoundSfx->StepCarryForTest(RoundSfx->ReadCarriedForTest(*CarrierShip, true), 0.25f);
			}

			TestTrue(TEXT("opens with the pickup, the loop, the armed and the warning sound"),
				Ids.Num() > 5 && Ids[1] == TEXT("CargoType.Frozen.Pickup") && Ids[2] == TEXT("CargoType.Frozen.CarryLoop on")
					&& Ids[3] == TEXT("Cargo.FrozenFrostLoop on") && Ids[4] == TEXT("CargoType.Frozen.RuleArmed") && Ids[5] == TEXT("CargoType.Frozen.WarningStart"));
			TestTrue(TEXT("at least three ticks"), CountId(TEXT("CargoType.Frozen.WarningTick")) >= 3);
			TestEqual(TEXT("one type failure"), CountId(TEXT("CargoType.Frozen.Failed")), 1);
			TestEqual(TEXT("one order failure"), CountId(TEXT("Order.RuleFailed")), 1);
			TestEqual(TEXT("no clear"), CountId(TEXT("CargoType.Frozen.WarningClear")), 0);
			TestEqual(TEXT("carry stopped"), CountId(TEXT("CargoType.Frozen.CarryLoop off")), 1);
			TestEqual(TEXT("frost stopped"), CountId(TEXT("Cargo.FrozenFrostLoop off")), 1);
			Ids.Reset();
		});
	});

	Describe("ship states", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("only records the first input", [this]()
		{
			StepStates(StateInput(0.f,1.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			ExpectIds(TEXT("first input"), {});
			StepStates(StateInput(0.f,1.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			ExpectIds(TEXT("same input"), {});
		});

		It("requests the energy sounds once per edge", [this]()
		{
			for (const float Energy : {0.5f, 0.f, 0.f, 0.5f, 1.f, 1.f})
			{
				StepStates(StateInput(Energy));
			}
			ExpectIds(TEXT("energy"), {TEXT("Ship.EnergyEmpty"), TEXT("Ship.EnergyFull")});
		});

		It("makes no energy request without a score component", [this]()
		{
			FSKKBShipStateInput Input = StateInput();
			Input.Energy01.Reset();
			StepStates(Input);
			StepStates(Input);
			ExpectIds(TEXT("no energy"), {});
			StepStates(StateInput(0.f));
			ExpectIds(TEXT("energy appears"), {});
		});

		It("requests the top speed once per reach and re-arms below the margin", [this]()
		{
			for (const float Share : {0.5f, 0.99f, 1.f, 0.95f, 0.99f, 0.9f, 0.99f})
			{
				StepStates(StateInput(0.5f,Share));
			}
			ExpectIds(TEXT("top speed"), {TEXT("Ship.TopSpeed"), TEXT("Ship.TopSpeed")});
		});

		It("does not request the top speed for a ship that is at it on the first input", [this]()
		{
			StepStates(StateInput(0.5f,1.f));
			StepStates(StateInput(0.5f,0.99f));
			ExpectIds(TEXT("already there"), {});
		});

		It("uses the profile's top speed fraction", [this]()
		{
			Guard->Profile->Ship.TopSpeedFraction = 0.5f;
			StepStates(StateInput(0.5f,0.2f));
			StepStates(StateInput(0.5f,0.5f));
			ExpectIds(TEXT("lower fraction"), {TEXT("Ship.TopSpeed")});
		});

		It("requests the expressway capture, the entry and the gate exit", [this]()
		{
			StepStates(StateInput());
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Captured));
			ExpectIds(TEXT("captured"), {TEXT("Expressway.Captured")});
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			ExpectIds(TEXT("riding"), {TEXT("Expressway.Enter")});
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::GateCooldown, ESKKBExpresswayFlow::GateFade));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::GateCooldown, ESKKBExpresswayFlow::None));
			StepStates(StateInput());
			ExpectIds(TEXT("gate exit"), {TEXT("Expressway.ExitGate")});
		});

		It("requests the entry from the free state and the side exit", [this]()
		{
			StepStates(StateInput());
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Captured, ESKKBExpresswayFlow::SideFade));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Captured, ESKKBExpresswayFlow::SideFade));
			ExpectIds(TEXT("side exit"), {TEXT("Expressway.Enter"), TEXT("Expressway.ExitSide")});
		});

		It("requests no exit sound for a hit that ends the ride", [this]()
		{
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Captured, ESKKBExpresswayFlow::None));
			ExpectIds(TEXT("hit"), {});
		});

		It("only records outside the gameplay view", [this]()
		{
			FSKKBShipStateInput Hidden = StateInput(0.5f);
			Hidden.bInGameplayView = false;
			StepStates(Hidden);
			Hidden.Energy01 = 0.f;
			StepStates(Hidden);
			ExpectIds(TEXT("hidden"), {});
			StepStates(StateInput(0.f));
			ExpectIds(TEXT("back in the view"), {});
		});

		It("records the first input again after a ship reset", [this]()
		{
			StepStates(StateInput(0.5f));
			Ship->OnReset.Broadcast();
			Ids.Reset();
			StepStates(StateInput(0.f));
			ExpectIds(TEXT("after reset"), {});
			StepStates(StateInput(0.5f));
			StepStates(StateInput(0.f));
			ExpectIds(TEXT("next edge"), {TEXT("Ship.EnergyEmpty")});
		});

		It("calls a combo low while its window has less than the fraction left", [this]()
		{
			FSKKBScoreSnapshot Snapshot;
			Snapshot.bComboActive = true;
			Snapshot.ComboWindowSeconds = 3.f;
			Snapshot.ComboTimeLeft = 0.5f;
			TestTrue(TEXT("0.5 of 3 s"), USKKBShipSfxComponent::IsComboLow(Snapshot, 0.25f));
			Snapshot.ComboTimeLeft = 1.f;
			TestFalse(TEXT("1 of 3 s"), USKKBShipSfxComponent::IsComboLow(Snapshot, 0.25f));
			Snapshot.ComboTimeLeft = 0.5f;
			Snapshot.bComboActive = false;
			TestFalse(TEXT("no combo"), USKKBShipSfxComponent::IsComboLow(Snapshot, 0.25f));
			Snapshot.bComboActive = true;
			Snapshot.ComboWindowSeconds = 0.f;
			TestFalse(TEXT("no window"), USKKBShipSfxComponent::IsComboLow(Snapshot, 0.25f));
		});

		It("reads the combo, the rider and the telemetry on a tick without a request", [this]()
		{
			Sfx()->TickForTest();
			Ids.Reset();
			Sfx()->TickForTest();
			ExpectIds(TEXT("quiet tick"), {});
		});
	});

	Describe("round states", [this]()
	{
		BeforeEach([this]() { SpawnRound(); });

		It("only records the first input", [this]()
		{
			StepRound(PlayingRound(5.f));
			ExpectIds(TEXT("first input"), {});
		});

		It("beeps once per whole second of the intro's last beats, then starts the round", [this]()
		{
			StepRound(WaitingRound());
			for (const float Left : {5.f, 4.2f, 3.f, 2.5f, 2.f, 1.f, 0.5f})
			{
				StepRound(IntroRound(Left));
			}
			StepRound(PlayingRound(180.f));
			StepRound(PlayingRound(179.5f));
			ExpectIds(TEXT("intro"), {TEXT("Round.CountdownBeep"), TEXT("Round.CountdownBeep"), TEXT("Round.CountdownBeep"), TEXT("Round.Start")});
		});

		It("beeps from the first input of an intro shorter than the beats", [this]()
		{
			StepRound(WaitingRound());
			StepRound(IntroRound(2.f));
			StepRound(IntroRound(1.5f));
			ExpectIds(TEXT("short intro"), {TEXT("Round.CountdownBeep")});
		});

		It("uses the profile's number of beats", [this]()
		{
			Guard->Profile->Round.IntroCountdownBeats = 1;
			StepRound(WaitingRound());
			for (const float Left : {5.f, 3.f, 2.f, 1.f})
			{
				StepRound(IntroRound(Left));
			}
			ExpectIds(TEXT("one beat"), {TEXT("Round.CountdownBeep")});
		});

		It("starts a round that has no intro, once", [this]()
		{
			StepRound(WaitingRound());
			StepRound(PlayingRound(180.f));
			StepRound(PlayingRound(179.f));
			ExpectIds(TEXT("start"), {TEXT("Round.Start")});
		});

		It("requests each time warning once as the time left crosses it", [this]()
		{
			StepRound(PlayingRound(180.f));
			for (const float Left : {61.f, 59.9f, 59.f, 30.5f, 29.9f, 29.f})
			{
				StepRound(PlayingRound(Left));
			}
			ExpectIds(TEXT("warnings"), {TEXT("Round.TimeWarning"), TEXT("Round.TimeWarning")});
		});

		It("skips a time warning that is not below the round length", [this]()
		{
			StepRound(PlayingRound(60.f, 60.f));
			for (const float Left : {59.f, 30.5f, 29.5f})
			{
				StepRound(PlayingRound(Left, 60.f));
			}
			ExpectIds(TEXT("60 s round"), {TEXT("Round.TimeWarning")});
		});

		It("requests a tick for each of the last seconds, ten times", [this]()
		{
			StepRound(PlayingRound(12.f));
			for (int32 Half = 23; Half >= 1; --Half)
			{
				StepRound(PlayingRound(Half * 0.5f));
			}
			StepRound(WaitingRound());
			TArray<FString> Ticks;
			Ticks.Init(TEXT("Round.FinalCountdownTick"), 10);
			ExpectIds(TEXT("final countdown"), Ticks);
		});

		It("arms the warnings and the countdown again for the next round", [this]()
		{
			StepRound(PlayingRound(180.f));
			StepRound(PlayingRound(59.f));
			StepRound(PlayingRound(29.f));
			StepRound(WaitingRound());
			StepRound(PlayingRound(180.f));
			StepRound(PlayingRound(59.f));
			StepRound(PlayingRound(29.f));
			ExpectIds(TEXT("two rounds"), {TEXT("Round.TimeWarning"), TEXT("Round.TimeWarning"), TEXT("Round.Start"),
				TEXT("Round.TimeWarning"), TEXT("Round.TimeWarning")});
		});

		It("requests the slow motion sounds on its edges, with or without a clock", [this]()
		{
			FSKKBRoundInput Input = WaitingRound();
			Input.bHasClock = false;
			StepRound(Input);
			Input.bSlowMotionPlaying = true;
			StepRound(Input);
			StepRound(Input);
			Input.bSlowMotionPlaying = false;
			StepRound(Input);
			ExpectIds(TEXT("slow motion"), {TEXT("Cargo.SlowMotionIn"), TEXT("Cargo.SlowMotionOut")});
		});

		It("makes no clock request without a clock", [this]()
		{
			FSKKBRoundInput Input = PlayingRound(180.f);
			Input.bHasClock = false;
			StepRound(Input);
			Input.TimeLeftS = 29.f;
			StepRound(Input);
			ExpectIds(TEXT("no clock"), {});
		});

		It("only records outside the gameplay view", [this]()
		{
			FSKKBRoundInput Hidden = WaitingRound();
			Hidden.bInGameplayView = false;
			StepRound(Hidden);
			Hidden = PlayingRound(180.f);
			Hidden.bInGameplayView = false;
			StepRound(Hidden);
			ExpectIds(TEXT("hidden"), {});
			StepRound(PlayingRound(179.f));
			ExpectIds(TEXT("back in the view"), {});
		});

		It("reads the intro and the countdown from the round clock", [this]()
		{
			Clock->BeginRoundForTest(true, 5.f);
			FSKKBRoundInput Read = RoundSfx->ReadRoundForTest(true, nullptr);
			TestTrue(TEXT("intro"), Read.bHasClock && Read.bIntroPlaying && !Read.bInPlay && !Read.bRunning);
			TestEqual(TEXT("intro left"), Read.IntroLeftS, 5.f);
			Clock->AdvanceForTest(1.f);
			TestEqual(TEXT("intro aged"), RoundSfx->ReadRoundForTest(true, nullptr).IntroLeftS, 4.f);
			Clock->AdvanceForTest(4.f);
			Read = RoundSfx->ReadRoundForTest(true, nullptr);
			TestTrue(TEXT("counting"), !Read.bIntroPlaying && Read.bInPlay && Read.bRunning);
			TestEqual(TEXT("duration"), Read.RoundDurationS, Clock->GetRoundDurationS());
			TestFalse(TEXT("no slow motion"), Read.bSlowMotionPlaying);
		});
	});

	Describe("banner and pause sounds", [this]()
	{
		BeforeEach([this]()
		{
			SpawnShip();
			SpawnRound();
		});

		It("requests no banner or HUD sound for the player's pickup", [this]()
		{
			Events->Publish(MakeDeliveryFact(World, DeliveryTags::CargoPickedUp, Ship, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA"))));
			for (const FName Id : Ids)
			{
				TestFalse(*FString::Printf(TEXT("%s is no banner or HUD sound"), *Id.ToString()),
					Id == FName(TEXT("Order.Banner")) || Id.ToString().StartsWith(TEXT("Hud.")));
			}
		});

		It("requests the pause and resume sounds as UI sounds", [this]()
		{
			const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
			SKKB_SFX_PLAY_UI(Ship, Profile, Round, Pause);
			SKKB_SFX_PLAY_UI(Ship, Profile, Round, Resume);
			ExpectIds(TEXT("pause"), {TEXT("Round.Pause"), TEXT("Round.Resume")});
			Guard->Profile->Round.Pause.Sound = MakeWave(false);
			SKKB_SFX_PLAY_UI(Ship, Profile, Round, Pause);
			TestEqual(TEXT("one sound started"), SKKBSfx::StartedSoundCountForTest(), 1);
		});

		It("has the planned defaults", [this]()
		{
			const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
			TestEqual(TEXT("beats"), Profile.Round.IntroCountdownBeats, 3);
			TestEqual(TEXT("top speed fraction"), Profile.Ship.TopSpeedFraction, 0.98f);
		});
	});

	Describe("gates", [this]()
	{
		It("requests the pass for a crossing against the axis, and the pass and the flash along it", [this]()
		{
			SpawnShip();
			AShootingGate* Gate = SpawnGate(FVector::ZeroVector);
			Gate->OnShipCrossed.Broadcast(*Gate, EGateCrossing::AgainstAxis);
			ExpectIds(TEXT("against"), {TEXT("GateShot.GatePass")});
			Gate->OnShipCrossed.Broadcast(*Gate, EGateCrossing::AlongAxis);
			ExpectIds(TEXT("along"), {TEXT("GateShot.GatePass"), TEXT("GateShot.GateFlash")});
		});

		It("binds a gate that exists before the ship plays", [this]()
		{
			AShootingGate* Gate = SpawnGate(FVector::ZeroVector);
			SpawnShip();
			Gate->OnShipCrossed.Broadcast(*Gate, EGateCrossing::AlongAxis);
			ExpectIds(TEXT("earlier gate"), {TEXT("GateShot.GatePass"), TEXT("GateShot.GateFlash")});
		});

		It("requests the pass and the flash when the ship really crosses the disc", [this]()
		{
			SpawnShip();
			AShootingGate* Gate = SpawnGate(FVector::ZeroVector);
			MoveShip(FVector(-1000.0, 0.0, 0.0));
			Gate->CheckShipCrossing(*Ship);
			MoveShip(FVector(1000.0, 0.0, 0.0));
			Gate->CheckShipCrossing(*Ship);
			ExpectIds(TEXT("real crossing"), {TEXT("GateShot.GatePass"), TEXT("GateShot.GateFlash")});
		});

		It("requests the snap sound once per entry into a gate's field, never on the first sample", [this]()
		{
			SpawnShip();
			SpawnGate(FVector::ZeroVector, 100.f, 1000.f);
			MoveShip(FVector(5000.0, 0.0, 0.0));
			Sfx()->TickForTest();
			Ids.Reset();
			MoveShip(FVector(500.0, 0.0, 0.0));
			Sfx()->TickForTest();
			ExpectIds(TEXT("entered"), {TEXT("GateShot.SnapEnter")});
			Sfx()->TickForTest();
			ExpectIds(TEXT("inside"), {});
			MoveShip(FVector(5000.0, 0.0, 0.0));
			Sfx()->TickForTest();
			MoveShip(FVector(500.0, 0.0, 0.0));
			Sfx()->TickForTest();
			ExpectIds(TEXT("entered again"), {TEXT("GateShot.SnapEnter")});
		});

		It("makes no snap request for a ship that starts inside a field", [this]()
		{
			SpawnShip();
			SpawnGate(FVector::ZeroVector, 100.f, 1000.f);
			MoveShip(FVector(500.0, 0.0, 0.0));
			Sfx()->TickForTest();
			Sfx()->TickForTest();
			ExpectIds(TEXT("starts inside"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("GateShot.GateHumLoop on")});
		});

		It("forgets the field state on a ship reset", [this]()
		{
			SpawnShip();
			SpawnGate(FVector::ZeroVector, 100.f, 1000.f);
			MoveShip(FVector(5000.0, 0.0, 0.0));
			Sfx()->TickForTest();
			Ship->OnReset.Broadcast();
			Ids.Reset();
			MoveShip(FVector(500.0, 0.0, 0.0));
			Sfx()->TickForTest();
			ExpectIds(TEXT("after reset"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
		});

		It("makes no snap request outside the gameplay view", [this]()
		{
			AViewFlowDirector* Director = SpawnRunningFlow();
			SpawnShip();
			SpawnGate(FVector::ZeroVector, 100.f, 1000.f);
			Director->Snap(TEXT("main"));
			MoveShip(FVector(5000.0, 0.0, 0.0));
			Sfx()->TickForTest();
			MoveShip(FVector(500.0, 0.0, 0.0));
			Sfx()->TickForTest();
			ExpectIds(TEXT("menu"), {});
		});

		It("ignores a gate without tuning and survives a destroyed gate", [this]()
		{
			SpawnShip();
			AShootingGate* Bare = World->SpawnActor<AShootingGate>(AShootingGate::StaticClass(), FTransform::Identity);
			AShootingGate* Gone = SpawnGate(FVector::ZeroVector, 100.f, 1000.f);
			Gone->Destroy();
			Sfx()->TickForTest();
			Sfx()->TickForTest();
			ExpectIds(TEXT("no tuning, destroyed"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("GateShot.GateHumLoop on")});
			TestNotNull(TEXT("bare gate"), Bare);
		});
	});

	Describe("sites", [this]()
	{
		const FDeliveryPlaceRef Place = DeliveryTest::MakePlace(TEXT("PlanetA"));
		const FVector SiteCentre = FVector(1000.0, 0.0, 0.0);

		/** A Pickup site for an order of a Special cargo; the ship's hold already holds one, so it is full. */
		auto SpawnRefusingSite = [this, Place, SiteCentre]()
		{
			UCargoTypeDefinition* Special = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			Special->SlotTag = DeliveryTags::CargoSlotSpecial;
			Ship->GetCargoHold()->Load(Special, FOrderId{ 999 }, Place);
			const FOrderId Id = Round.Board->Add(Special, Place, DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
			ADeliverySite* Site = World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform(SiteCentre));
			if (TestNotNull(TEXT("site"), Site))
			{
				Site->Initialize(EDeliverySitePurpose::Pickup, 100.f, Id, Place, Round.Board, Round.Router);
			}
			return Site;
		};

		BeforeEach([this]()
		{
			SpawnShip();
			Round = DeliveryTest::SpawnRound(World);
		});

		It("requests the site sound for an entry and nothing for a ship that stays", [this, SpawnRefusingSite, SiteCentre]()
		{
			ADeliverySite* Site = SpawnRefusingSite();
			MoveShip(SiteCentre);
			Site->CheckShipArrival(*Ship);
			Site->CheckShipArrival(*Ship);
			ExpectIds(TEXT("entry and refusal"), {TEXT("Cargo.SiteEnter"), TEXT("Cargo.HoldFull")});
		});

		It("requests the site sound again after the ship left and came back", [this, SpawnRefusingSite, SiteCentre]()
		{
			ADeliverySite* Site = SpawnRefusingSite();
			MoveShip(SiteCentre);
			Site->CheckShipArrival(*Ship);
			Site->ForgetShipLocation();
			MoveShip(SiteCentre * 10.0);
			Site->CheckShipArrival(*Ship);
			Site->ForgetShipLocation();
			MoveShip(SiteCentre);
			Site->CheckShipArrival(*Ship);
			ExpectIds(TEXT("two entries"), {TEXT("Cargo.SiteEnter"), TEXT("Cargo.HoldFull"), TEXT("Cargo.SiteEnter"), TEXT("Cargo.HoldFull")});
		});

		It("requests only the site sound when the hold has room", [this, Place, SiteCentre]()
		{
			UCargoTypeDefinition* Special = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			Special->SlotTag = DeliveryTags::CargoSlotSpecial;
			const FOrderId Id = Round.Board->Add(Special, Place, DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
			ADeliverySite* Site = World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform(SiteCentre));
			Site->Initialize(EDeliverySitePurpose::Pickup, 100.f, Id, Place, Round.Board, Round.Router);
			MoveShip(SiteCentre);
			Site->CheckShipArrival(*Ship);
			ExpectIds(TEXT("room"), {TEXT("Cargo.SiteEnter")});
		});
	});

	Describe("boundary", [this]()
	{
		It("measures the distance to a sphere, a box and a squashed spheroid", [this]()
		{
			WorldBoundaryMath::FBoundary Sphere;
			Sphere.Extent = 1000.0;
			TestEqual(TEXT("sphere inside"), WorldBoundaryMath::DistanceToBoundaryCm(Sphere, FVector(900.0, 0.0, 0.0)), 100.0);
			TestEqual(TEXT("sphere beyond"), WorldBoundaryMath::DistanceToBoundaryCm(Sphere, FVector(1100.0, 0.0, 0.0)), -100.0);

			WorldBoundaryMath::FBoundary Box = Sphere;
			Box.Shape = EWorldBoundaryShape::Box;
			TestEqual(TEXT("box"), WorldBoundaryMath::DistanceToBoundaryCm(Box, FVector(900.0, 200.0, -300.0)), 100.0);

			WorldBoundaryMath::FBoundary Spheroid = Sphere;
			Spheroid.Shape = EWorldBoundaryShape::Spheroid;
			Spheroid.Height = 500.0;
			TestEqual(TEXT("spheroid pole"), WorldBoundaryMath::DistanceToBoundaryCm(Spheroid, FVector(0.0, 0.0, 400.0)), 200.0);
		});

		It("requests the impact sound at the contact point", [this]()
		{
			SpawnShip();
			Ship->OnBoundaryImpact.Broadcast(FVector(10.0, 20.0, 30.0));
			ExpectIds(TEXT("impact"), {TEXT("Contact.BoundaryImpact")});
		});

		It("turns the warning loop on within the warning distance and off away from it", [this]()
		{
			SpawnShip();
			Ship->GetBody()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ship/SM_SKKBShipCollision.SM_SKKBShipCollision")));
			AWorldBoundaryActor* Boundary = World->SpawnActor<AWorldBoundaryActor>();
			Boundary->ExtentCm = 100000.f;
			Boundary->DispatchBeginPlay();
			const auto Sample = [this, Boundary](double ClearanceM)
			{
				MoveShip(FVector(Boundary->ExtentCm - ClearanceM * 100.0, 0.0, 0.0));
				static_cast<AActor*>(Ship)->Tick(0.016f);
				Sfx()->TickForTest();
			};
			Sample(300);
			ExpectIds(TEXT("delivery route"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
			Sample(160);
			ExpectIds(TEXT("approaching"), {});
			Sample(150);
			ExpectIds(TEXT("enter"), {TEXT("Contact.BoundaryWarningLoop on")});
			Sample(149);
			Sample(160);
			ExpectIds(TEXT("hysteresis"), {});
			Sample(175);
			ExpectIds(TEXT("exit"), {TEXT("Contact.BoundaryWarningLoop off")});
			Sample(176);
			ExpectIds(TEXT("safe"), {});
			Sample(100);
			ExpectIds(TEXT("re-enter"), {TEXT("Contact.BoundaryWarningLoop on")});
			Ship->ResetToSpawn();
			static_cast<AActor*>(Ship)->Tick(0.016f);
			Sfx()->TickForTest();
			ExpectIds(TEXT("reset"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Contact.BoundaryWarningLoop off"),
				TEXT("Ship.Reset"), TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
		});

		It("makes no warning request in a level without a boundary", [this]()
		{
			SpawnShip();
			MoveShip(FVector(1.0e9, 0.0, 0.0));
			Sfx()->TickForTest();
			ExpectIds(TEXT("no boundary"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
		});
	});

	Describe("hold and absorb", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("requests the hold-full sound when the hold becomes full, and records a hold that starts full", [this]()
		{
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true));
			ExpectIds(TEXT("starts full"), {});
			StepStates(StateInput());
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true));
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true));
			ExpectIds(TEXT("became full"), {TEXT("Cargo.HoldFull")});
		});

		It("makes no hold-full request outside the gameplay view", [this]()
		{
			StepStates(StateInput());
			FSKKBShipStateInput Full = StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true);
			Full.bInGameplayView = false;
			StepStates(Full);
			ExpectIds(TEXT("menu"), {});
		});

		It("reports the ring as absorbing from AbsorbAll until its cargo is removed", [this]()
		{
			ACargoRing* Ring = World->SpawnActor<ACargoRing>();
			if (!TestNotNull(TEXT("ring"), Ring))
			{
				return;
			}
			TestFalse(TEXT("idle"), Ring->IsAbsorbing());
			Ring->AbsorbAll();
			TestTrue(TEXT("absorbing"), Ring->IsAbsorbing());
			Ring->RemoveAllCargo();
			TestFalse(TEXT("removed"), Ring->IsAbsorbing());
		});
	});

	Describe("cargo shots", [this]()
	{
		BeforeEach([this]()
		{
			SpawnRoundWithShots();
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
		});

		It("completes skipped shot cues once and discards cancelled cues", [this]()
		{
			FDeliveryFact Launch = MakeDeliveryFact(World, DeliveryTags::CargoLaunched, nullptr, FOrderId(), CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")));
			Launch.ShotId = 12;
			Events->Publish(Launch);
			Events->Publish(Launch);
			ExpectIds(TEXT("form once"), {TEXT("GateShot.BubbleForm")});
			FCargoShot Cancelled = MakeShot();
			Cancelled.ShotId = 12;
			Shots()->OnShotCancelled.Broadcast(Cancelled);
			PublishDelivered(EDestinationKind::ShipArrival);
			ExpectIds(TEXT("no success"), {TEXT("Cargo.Delivered")});
			Launch.ShotId++;
			Events->Publish(Launch);
			PublishDelivered(EDestinationKind::GateShot);
			ExpectIds(TEXT("short flight"), {TEXT("GateShot.BubbleForm"), TEXT("Cargo.Delivered"),
				TEXT("GateShot.BubblePop"), TEXT("GateShot.Capture"), TEXT("GateShot.Impact")});
		});

		It("requests the type's launch sound for a launched cargo, none without an entry", [this]()
		{
			Fact(DeliveryTags::CargoLaunched);
			ExpectIds(TEXT("no entry"), {});
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Fact(DeliveryTags::CargoLaunched);
			ExpectIds(TEXT("entry"), {TEXT("CargoType.Frozen.Launched")});
		});

		It("delays each delivery after its contact by the real seconds that pass", [this]()
		{
			Guard->Profile->Cargo.DeliveredAfterContactS = 0.42f;
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			PublishDelivered(EDestinationKind::GateShot);
			ExpectIds(TEXT("hit first"), {TEXT("CargoType.Frozen.ShotHit"), TEXT("GateShot.Impact")});
			RoundSfx->AdvanceCargoForTest(0.2f);
			PublishDelivered(EDestinationKind::ShipArrival);
			RoundSfx->AdvanceCargoForTest(0.22f);
			ExpectIds(TEXT("gate"), {TEXT("Cargo.Delivered")});
			RoundSfx->AdvanceCargoForTest(0.2f);
			ExpectIds(TEXT("direct"), {TEXT("Cargo.Delivered")});
		});

		It("requests the hit sound with the delivery of a gate shot only", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			PublishDelivered(EDestinationKind::GateShot);
			ExpectIds(TEXT("gate shot"), {TEXT("Cargo.Delivered"), TEXT("CargoType.Frozen.ShotHit"), TEXT("GateShot.Impact")});
			PublishDelivered(EDestinationKind::ShipArrival);
			ExpectIds(TEXT("ship arrival"), {TEXT("Cargo.Delivered")});
		});

		It("requests the miss sound for a shot that landed undelivered and for a cancelled shot", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			Shots()->OnShotLandedUndelivered.Broadcast(MakeShot());
			Shots()->OnShotCancelled.Broadcast(MakeShot());
			ExpectIds(TEXT("miss"), {TEXT("CargoType.Frozen.ShotMissed"), TEXT("CargoType.Frozen.ShotMissed")});
		});

		It("requests no miss sound for a type without an entry", [this]()
		{
			Shots()->OnShotLandedUndelivered.Broadcast(MakeShot());
			ExpectIds(TEXT("no entry"), {});
		});

		It("runs the flight loop of the first shot's type and stops it when the shot ends", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			ExpectIds(TEXT("on"), {TEXT("CargoType.Frozen.ShotFlightLoop on")});
			RoundSfx->StepShotLoopForTest(FGameplayTag(), true);
			ExpectIds(TEXT("off"), {TEXT("CargoType.Frozen.ShotFlightLoop off")});
			TestFalse(TEXT("voice off"), RoundSfx->GetShotVoiceForTest().bOn);
		});

		It("stops the flight loop outside the gameplay view and at the end of play", [this]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, false);
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			Ids.Reset();
			RoundHolder->Destroy();
			ExpectIds(TEXT("end play"), {TEXT("CargoType.Frozen.ShotFlightLoop off")});
		});

		It("starts no flight loop for a type without an entry", [this]()
		{
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			ExpectIds(TEXT("no entry"), {});
		});

		It("reads no shot type while nothing flies", [this]()
		{
			TestFalse(TEXT("no shot"), RoundSfx->ReadFirstShotTypeForTest().IsValid());
		});
	});

	Describe("gate shot timing", [this]()
	{
		It("pops the bubble after its time and captures once inside the closing window", [this]()
		{
			// The ship's hold hears pickups from the game state, so the round components live there.
			AGameStateBase* GameState = World->SpawnActor<AGameStateBase>();
			World->SetGameState(GameState);
			RoundHolder = GameState;
			Events = DeliveryTest::AddComponent<UDeliveryEventsComponent>(*RoundHolder);
			UOrderBoardComponent* Board = DeliveryTest::AddComponent<UOrderBoardComponent>(*RoundHolder);
			UDeliveryRouterComponent* Router = DeliveryTest::AddComponent<UDeliveryRouterComponent>(*RoundHolder);
			DeliveryTest::AddComponent<UCargoShotComponent>(*RoundHolder);
			RoundSfx = DeliveryTest::AddComponent<USKKBRoundSfxComponent>(*RoundHolder);
			RoundHolder->DispatchBeginPlay();
			SpawnShip();

			const FDeliveryPlaceRef Target = DeliveryTest::MakePlace(TEXT("planet-0"));
			UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, Target.SystemId);
			Definition->Orbits.AddDefaulted();
			Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
			Definition->AssignMissingIds();
			const FTransform Where(FVector(0.0, 0.0, -5000.0));
			AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
			System->Definition = Definition;
			System->FinishSpawning(Where);

			UCargoShotMotion* ShotMotion = NewObject<UCargoShotMotion>(GetTransientPackage());
			ShotMotion->SpeedCmS = 1000000.f;
			ShotMotion->MinDurationS = 1.f;
			ShotMotion->MaxDurationS = 1.f;
			ShotMotion->CaptureClosingS = 0.3f;
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
			CargoType->SlotTag = DeliveryTags::CargoSlotSpecial;
			CargoType->ShotMotion = ShotMotion;
			const FOrderId Id = Board->Add(CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeGateShot(Target.SystemId, Target.PlanetId));
			Board->TryPickup(Id, Ship);
			Ids.Reset();
			if (!TestTrue(TEXT("launched"), Router->ReportGatePass(Ship, FVector(5000.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0))))
			{
				return;
			}
			TestEqual(TEXT("bubble formed"), CountId(TEXT("GateShot.BubbleForm")), 1);
			TestEqual(TEXT("no capture at launch"), CountId(TEXT("GateShot.Capture")), 0);

			Shots()->Advance(0.5f);
			RoundSfx->AdvanceShotsForTest(0.5);
			TestEqual(TEXT("no pop half way"), CountId(TEXT("GateShot.BubblePop")), 0);
			TestEqual(TEXT("no capture before the closing window"), CountId(TEXT("GateShot.Capture")), 0);

			Shots()->Advance(0.3f);
			RoundSfx->AdvanceShotsForTest(0.3);
			TestEqual(TEXT("no pop before its time"), CountId(TEXT("GateShot.BubblePop")), 0);
			TestEqual(TEXT("capture inside the closing window"), CountId(TEXT("GateShot.Capture")), 1);

			RoundSfx->AdvanceShotsForTest(0.25);
			TestEqual(TEXT("pop at its time"), CountId(TEXT("GateShot.BubblePop")), 1);
			TestEqual(TEXT("one capture"), CountId(TEXT("GateShot.Capture")), 1);

			Shots()->Advance(0.3f);
			TestEqual(TEXT("impact"), CountId(TEXT("GateShot.Impact")), 1);
			TestEqual(TEXT("one pop in all"), CountId(TEXT("GateShot.BubblePop")), 1);
			TestEqual(TEXT("one capture in all"), CountId(TEXT("GateShot.Capture")), 1);
		});
	});

	Describe("receivers and guide", [this]()
	{
		BeforeEach([this]() { SpawnRoundWithShots(); });

		It("requests the received sound for any receiver of the world, also one added later", [this]()
		{
			UCargoReceiverComponent* Receiver = DeliveryTest::AddComponent<UCargoReceiverComponent>(*RoundHolder);
			Receiver->Receive(FVector::ForwardVector);
			ExpectIds(TEXT("received"), {TEXT("Cargo.Received")});
		});

		It("requests the guide sound when the target stop changes, never on the first sample", [this]()
		{
			StepRound(GuideRound(TEXT("PlanetA")));
			StepRound(GuideRound(TEXT("PlanetA")));
			ExpectIds(TEXT("first and same"), {});
			StepRound(GuideRound(TEXT("PlanetB")));
			ExpectIds(TEXT("changed"), {TEXT("Order.GuideTargetChanged")});
			StepRound(WaitingRound());
			ExpectIds(TEXT("none"), {});
			StepRound(GuideRound(TEXT("PlanetB")));
			ExpectIds(TEXT("back"), {TEXT("Order.GuideTargetChanged")});
		});

		It("reads the stop the destination arrow chooses, not the board's first stop", [this]()
		{
			SpawnShip();
			UOrderBoardComponent* Board = DeliveryTest::AddComponent<UOrderBoardComponent>(*RoundHolder);
			TestFalse(TEXT("no order"), RoundSfx->ReadRoundForTest(true, Ship).GuideTargetStop.IsSet());

			UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, DeliveryTest::MakePlace(NAME_None).SystemId);
			Definition->Orbits.AddDefaulted();
			Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
			Definition->AssignMissingIds();
			AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
			System->Definition = Definition;
			System->FinishSpawning(FTransform::Identity);
			const FDeliveryPlaceRef PlacedPickup = DeliveryTest::MakePlace(TEXT("planet-0"));
			Board->Add(nullptr, DeliveryTest::MakePlace(TEXT("NoSuchPlanet")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
			Board->Add(nullptr, PlacedPickup, DeliveryTest::MakeShipArrival(TEXT("PlanetB")));

			const TOptional<DestinationGuide::FStop> Stop = RoundSfx->ReadRoundForTest(true, Ship).GuideTargetStop;
			if (TestTrue(TEXT("a stop with a location"), Stop.IsSet()))
			{
				TestTrue(TEXT("the placed pickup planet"), Stop->Place == PlacedPickup);
			}
			TestFalse(TEXT("no ship, no target"), RoundSfx->ReadRoundForTest(true, nullptr).GuideTargetStop.IsSet());
		});
	});

	Describe("stage 4 fail safe", [this]()
	{
		/** Drives every stage 4 request once with the world patterns above. */
		auto DriveStage4 = [this]()
		{
			SpawnShip();
			SpawnRoundWithShots();
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
			AShootingGate* Gate = SpawnGate(FVector::ZeroVector);
			Gate->OnShipCrossed.Broadcast(*Gate, EGateCrossing::AlongAxis);
			ADeliverySite* Site = World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform::Identity);
			Site->OnShipEntered.Broadcast(*Site, EDeliverySitePurpose::Pickup);
			Site->OnPickupRefused.Broadcast(*Site);
			Ship->OnBoundaryImpact.Broadcast(FVector::ZeroVector);
			StepStates(StateInput());
			StepStates(StateInput(0.5f,0.f, ESKKBExpresswayRide::Free, ESKKBExpresswayFlow::None, true));
			FSKKBShipLoopInput Loops = ViewInput();
			Loops.bNearBoundary = Loops.bAbsorbing = true;
			Sfx()->StepLoopsForTest(Loops);
			Sfx()->StepLoopsForTest(FSKKBShipLoopInput());
			Fact(DeliveryTags::CargoLaunched);
			PublishDelivered(EDestinationKind::GateShot);
			Shots()->OnShotLandedUndelivered.Broadcast(MakeShot());
			Shots()->OnShotCancelled.Broadcast(MakeShot());
			RoundSfx->StepShotLoopForTest(DeliveryTags::CargoTypeFrozen, true);
			RoundSfx->StepShotLoopForTest(FGameplayTag(), true);
			DeliveryTest::AddComponent<UCargoReceiverComponent>(*RoundHolder)->Receive(FVector::ForwardVector);
			StepRound(GuideRound(TEXT("PlanetA")));
			StepRound(GuideRound(TEXT("PlanetB")));
		};
		const TArray<FString> WithoutTypeEntry = {TEXT("GateShot.GatePass"), TEXT("GateShot.GateFlash"), TEXT("Cargo.SiteEnter"), TEXT("Cargo.HoldFull"),
			TEXT("Contact.BoundaryImpact"), TEXT("Cargo.HoldFull"), TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("Contact.BoundaryWarningLoop on"),
			TEXT("Cargo.AbsorbLoop on"), TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Contact.BoundaryWarningLoop off"),
			TEXT("Cargo.AbsorbLoop off"), TEXT("Cargo.Delivered"), TEXT("GateShot.Impact"), TEXT("Cargo.Received"), TEXT("Order.GuideTargetChanged")};
		const TArray<FString> WithTypeEntry = {TEXT("GateShot.GatePass"), TEXT("GateShot.GateFlash"), TEXT("Cargo.SiteEnter"), TEXT("Cargo.HoldFull"),
			TEXT("Contact.BoundaryImpact"), TEXT("Cargo.HoldFull"), TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("Contact.BoundaryWarningLoop on"),
			TEXT("Cargo.AbsorbLoop on"), TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Contact.BoundaryWarningLoop off"),
			TEXT("Cargo.AbsorbLoop off"), TEXT("CargoType.Frozen.Launched"), TEXT("Cargo.Delivered"), TEXT("CargoType.Frozen.ShotHit"), TEXT("GateShot.Impact"),
			TEXT("CargoType.Frozen.ShotMissed"), TEXT("CargoType.Frozen.ShotMissed"), TEXT("CargoType.Frozen.ShotFlightLoop on"),
			TEXT("CargoType.Frozen.ShotFlightLoop off"), TEXT("Cargo.Received"), TEXT("Order.GuideTargetChanged")};

		It("requests every stage 4 moment with every slot empty and starts no sound", [this, DriveStage4, WithTypeEntry]()
		{
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			DriveStage4();
			ExpectIds(TEXT("empty slots"), WithTypeEntry);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});

		It("requests the moments that need no type entry with no profile in the settings and starts no sound", [this, DriveStage4, WithoutTypeEntry]()
		{
			TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, nullptr);
			DriveStage4();
			ExpectIds(TEXT("no profile"), WithoutTypeEntry);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});

		It("makes no request for any of them outside the gameplay view", [this]()
		{
			AViewFlowDirector* Director = SpawnRunningFlow();
			SpawnShip();
			SpawnRoundWithShots();
			Director->Snap(TEXT("main"));
			Ids.Reset();
			AShootingGate* Gate = SpawnGate(FVector::ZeroVector);
			Gate->OnShipCrossed.Broadcast(*Gate, EGateCrossing::AlongAxis);
			Ship->OnBoundaryImpact.Broadcast(FVector::ZeroVector);
			AddTypeEntry(DeliveryTags::CargoTypeFrozen);
			CargoType->TypeId = DeliveryTags::CargoTypeFrozen;
			Fact(DeliveryTags::CargoLaunched);
			Shots()->OnShotLandedUndelivered.Broadcast(MakeShot());
			DeliveryTest::AddComponent<UCargoReceiverComponent>(*RoundHolder)->Receive(FVector::ForwardVector);
			ExpectIds(TEXT("menu"), {});
		});
	});

	Describe("fail safe", [this]()
	{
		/** Drives one trigger of each component and returns the requested Ids. */
		auto DriveEverything = [this]()
		{
			SpawnShip();
			SpawnRound();
			Ship->OnAfterburnerChanged.Broadcast(true);
			Contact(SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 100.f), 80.f);
			ScoreEvent(ESKKBScoreEventKind::Delivery, 1.f);
			Ship->GetScoreComponent()->OnScoreSettled.Broadcast(ESKKBSettleKind::Auto, 1.0);
			Fact(DeliveryTags::CargoPickedUp);
			Clock->OnRoundEnded.Broadcast();
		};
		const TArray<FString> Everything = {TEXT("Ship.AfterburnerOn"), TEXT("Contact.PlanetImpact"), TEXT("Contact.ImpactHeavy"),
			TEXT("Score.Delivery"), TEXT("Score.Tick"), TEXT("Score.Payout"), TEXT("Cargo.Pickup"), TEXT("Round.End")};

		It("requests the same with an empty profile", [this, DriveEverything, Everything]()
		{
			DriveEverything();
			ExpectIds(TEXT("empty profile"), Everything);
		});

		It("requests the same with no profile in the settings", [this, DriveEverything, Everything]()
		{
			TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, nullptr);
			DriveEverything();
			ExpectIds(TEXT("no profile"), Everything);
		});

		It("plays a one-shot sound without failing", [this]()
		{
			Guard->Profile->Ship.AfterburnerOn.Sound = MakeWave(false);
			SpawnShip();
			Ship->OnAfterburnerChanged.Broadcast(true);
			ExpectIds(TEXT("plain sound"), {TEXT("Ship.AfterburnerOn")});
		});

		It("requests a looping sound in a one-shot slot and warns once", [this]()
		{
			Guard->Profile->Ship.AfterburnerOn.Sound = MakeWave(true);
			AddExpectedError(TEXT("loops and is not played"), EAutomationExpectedErrorFlags::Contains, 1);
			SpawnShip();
			Ship->OnAfterburnerChanged.Broadcast(true);
			Ship->OnAfterburnerChanged.Broadcast(true);
			ExpectIds(TEXT("looping"), {TEXT("Ship.AfterburnerOn"), TEXT("Ship.AfterburnerOn")});
		});

		It("keeps the ship events working without a score component", [this]()
		{
			SpawnShip(false);
			Ship->OnAfterburnerChanged.Broadcast(true);
			Contact(World->SpawnActor<AActor>(), 10.f);
			ExpectIds(TEXT("no score"), {TEXT("Ship.AfterburnerOn"), TEXT("Contact.ImpactLight")});
		});

		It("keeps the round events working without a round clock", [this]()
		{
			RoundHolder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
			Events = DeliveryTest::AddComponent<UDeliveryEventsComponent>(*RoundHolder);
			DeliveryTest::AddComponent<USKKBRoundSfxComponent>(*RoundHolder);
			RoundHolder->DispatchBeginPlay();
			Fact(DeliveryTags::CargoPickedUp);
			ExpectIds(TEXT("no clock"), {TEXT("Cargo.Pickup")});
		});

		/** Drives every polled state edge of both components once; no slot holds a sound. */
		auto DriveStates = [this]()
		{
			SpawnShip();
			SpawnRound();
			StepStates(StateInput(0.5f,0.f));
			StepStates(StateInput(0.f,0.99f, ESKKBExpresswayRide::Captured));
			StepStates(StateInput(1.f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			StepStates(StateInput(1.f,0.f, ESKKBExpresswayRide::GateCooldown, ESKKBExpresswayFlow::GateFade));
			StepStates(StateInput(1.f,0.f, ESKKBExpresswayRide::Riding, ESKKBExpresswayFlow::Ride));
			StepStates(StateInput(1.f,0.f, ESKKBExpresswayRide::Captured, ESKKBExpresswayFlow::SideFade));
			StepRound(WaitingRound());
			StepRound(IntroRound(3.f));
			StepRound(PlayingRound(180.f));
			StepRound(PlayingRound(59.f));
			StepRound(PlayingRound(9.5f));
			FSKKBRoundInput Slow = PlayingRound(9.4f);
			Slow.bSlowMotionPlaying = true;
			StepRound(Slow);
			StepRound(PlayingRound(9.2f));
			SKKB_SFX_PLAY_UI(Ship, USKKBSfxProfile::Get(), Round, Pause);
		};
		const TArray<FString> AllStates = {TEXT("Ship.EnergyEmpty"), TEXT("Ship.TopSpeed"), TEXT("Expressway.Captured"),
			TEXT("Ship.EnergyFull"), TEXT("Expressway.Enter"), TEXT("Expressway.ExitGate"), TEXT("Expressway.Enter"),
			TEXT("Expressway.ExitSide"), TEXT("Round.CountdownBeep"), TEXT("Round.Start"), TEXT("Round.TimeWarning"), TEXT("Round.TimeWarning"),
			TEXT("Round.FinalCountdownTick"), TEXT("Cargo.SlowMotionIn"), TEXT("Cargo.SlowMotionOut"), TEXT("Round.Pause")};

		It("requests the polled state sounds with every slot empty and creates no sound", [this, DriveStates, AllStates]()
		{
			DriveStates();
			ExpectIds(TEXT("empty slots"), AllStates);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});

		It("requests the polled state sounds with no profile in the settings", [this, DriveStates, AllStates]()
		{
			TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, nullptr);
			DriveStates();
			ExpectIds(TEXT("no profile"), AllStates);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});

		It("makes no request without a world", [this]()
		{
			SKKBSfx::Play(nullptr, FSKKBSfx(), TEXT("Ship.Reset"));
			ExpectIds(TEXT("no world"), {});
		});
	});

	Describe("loops", [this]()
	{
		struct FLoopCase
		{
			const TCHAR* Name;
			TFunction<void(FSKKBShipLoopInput&, bool)> Set;
			const TCHAR* OnId;
			const TCHAR* OffId;
		};
		const TArray<FLoopCase> Cases = {
			{TEXT("afterburner"), [](FSKKBShipLoopInput& In, bool bOn) { In.bAfterburner = bOn; }, TEXT("Ship.AfterburnerLoop on"), TEXT("Ship.AfterburnerLoop off")},
			{TEXT("drift"), [](FSKKBShipLoopInput& In, bool bOn) { In.bDrifting = bOn; }, TEXT("Ship.DriftLoop on"), TEXT("Ship.DriftLoop off")},
			{TEXT("brake"), [](FSKKBShipLoopInput& In, bool bOn) { In.bHandbrake = bOn; }, TEXT("Ship.BrakeLoop on"), TEXT("Ship.BrakeLoop off")},
			{TEXT("slide"), [](FSKKBShipLoopInput& In, bool bOn) { In.bSliding = bOn; }, TEXT("Contact.SlideLoop on"), TEXT("Contact.SlideLoop off")},
			{TEXT("combo low"), [](FSKKBShipLoopInput& In, bool bOn) { In.bComboLow = bOn; }, TEXT("Score.ComboLowLoop on"), TEXT("Score.ComboLowLoop off")},
			{TEXT("expressway ride"), [](FSKKBShipLoopInput& In, bool bOn) { In.bRiding = bOn; }, TEXT("Expressway.RideLoop on"), TEXT("Expressway.RideLoop off")},
			{TEXT("boundary warning"), [](FSKKBShipLoopInput& In, bool bOn) { In.bNearBoundary = bOn; }, TEXT("Contact.BoundaryWarningLoop on"), TEXT("Contact.BoundaryWarningLoop off")},
			{TEXT("cargo absorb"), [](FSKKBShipLoopInput& In, bool bOn) { In.bAbsorbing = bOn; }, TEXT("Cargo.AbsorbLoop on"), TEXT("Cargo.AbsorbLoop off")},
			{TEXT("fog"), [](FSKKBShipLoopInput& In, bool bOn) { In.bInFog = bOn; }, TEXT("Environment.FogLoop on"), TEXT("Environment.FogLoop off")},
		};

		BeforeEach([this]() { SpawnShip(); });

		It("tracks charge edges, skipped levels, release priority and cancellation", [this]()
		{
			FSKKBShipLoopInput Input = ViewInput();
			Input.bDrifting = true;
			Sfx()->StepLoopsForTest(Input);
			Ids.Reset();
			Input.DriftCharge = 0.1f;
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("start"), {TEXT("Ship.DriftChargeStart"), TEXT("Ship.DriftChargeLoop on")});
			Input.DriftCharge = 1.f;
			Sfx()->StepLoopsForTest(Input);
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("max fallback"), {TEXT("Ship.DriftChargeLevelUp")});
			Ship->OnDriftBoost.Broadcast(3);
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("release"), {TEXT("Ship.DriftBoost"), TEXT("Ship.DriftChargeLoop off")});
			Guard->Profile->Ship.DriftChargeMax.Sound = MakeWave(false);
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("max"), {TEXT("Ship.DriftChargeStart"), TEXT("Ship.DriftChargeMax"), TEXT("Ship.DriftChargeLoop on")});
			Input.DriftCharge = 0.f;
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("cancel"), {TEXT("Ship.DriftChargeEnd"), TEXT("Ship.DriftChargeLoop off")});
		});

		It("starts the engine and the wind loop on entering the gameplay view, once", [this]()
		{
			Sfx()->StepLoopsForTest(FSKKBShipLoopInput());
			ExpectIds(TEXT("outside the view"), {});
			for (int32 Step = 0; Step < 5; ++Step)
			{
				Sfx()->StepLoopsForTest(ViewInput());
			}
			ExpectIds(TEXT("in the view"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
		});

		It("wants the brake loop only while the held drift button really slows the ship", [this]()
		{
			FFlightControlParams Control;
			Control.DriftHoldSpeed = 30.f;
			Control.DriftMaxSpeed = 40.f;
			using FShip = USKKBShipSfxComponent;
			TestTrue(TEXT("held, above the button-only speed by more than 1 m/s"), FShip::IsBrakeLoopWanted(true, false, 31.5f, 0.f, Control));
			TestFalse(TEXT("held, within 1 m/s of the target"), FShip::IsBrakeLoopWanted(true, false, 30.5f, 0.f, Control));
			TestFalse(TEXT("held, under the target (it speeds up)"), FShip::IsBrakeLoopWanted(true, false, 10.f, 0.f, Control));
			TestFalse(TEXT("not held"), FShip::IsBrakeLoopWanted(false, false, 60.f, 0.f, Control));
			TestFalse(TEXT("drifting"), FShip::IsBrakeLoopWanted(true, true, 60.f, 0.f, Control));
			TestFalse(TEXT("full throttle raises the target to 40"), FShip::IsBrakeLoopWanted(true, false, 35.f, 1.f, Control));
			TestTrue(TEXT("full throttle, above 41"), FShip::IsBrakeLoopWanted(true, false, 41.5f, 1.f, Control));
			TestFalse(TEXT("half throttle: target 35"), FShip::IsBrakeLoopWanted(true, false, 35.5f, 0.5f, Control));
		});

		for (const FLoopCase& Case : Cases)
		{
			It(*FString::Printf(TEXT("requests the %s loop on and off once per edge"), Case.Name), [this, Case]()
			{
				FSKKBShipLoopInput Input = ViewInput();
				Sfx()->StepLoopsForTest(Input);
				Ids.Reset();
				Case.Set(Input, true);
				for (int32 Step = 0; Step < 5; ++Step)
				{
					Sfx()->StepLoopsForTest(Input);
				}
				ExpectIds(Case.Name, {Case.OnId});
				Case.Set(Input, false);
				for (int32 Step = 0; Step < 5; ++Step)
				{
					Sfx()->StepLoopsForTest(Input);
				}
				ExpectIds(Case.Name, {Case.OffId});
			});

			It(*FString::Printf(TEXT("keeps the %s loop off outside the gameplay view"), Case.Name), [this, Case]()
			{
				FSKKBShipLoopInput Input;
				Case.Set(Input, true);
				Sfx()->StepLoopsForTest(Input);
				ExpectIds(Case.Name, {});
			});
		}

		It("turns every loop off on leaving the gameplay view", [this]()
		{
			FSKKBShipLoopInput Input = ViewInput();
			Input.bAfterburner = Input.bDrifting = Input.bHandbrake = Input.bSliding = Input.bComboLow = Input.bRiding = Input.bNearBoundary = Input.bAbsorbing = true;
			Sfx()->StepLoopsForTest(Input);
			Ids.Reset();
			Input.bInGameplayView = false;
			Sfx()->StepLoopsForTest(Input);
			ExpectIds(TEXT("left the view"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Ship.AfterburnerLoop off"),
				TEXT("Ship.DriftLoop off"), TEXT("Ship.BrakeLoop off"), TEXT("Contact.SlideLoop off"), TEXT("Score.ComboLowLoop off"),
				TEXT("Expressway.RideLoop off"), TEXT("Contact.BoundaryWarningLoop off"), TEXT("Cargo.AbsorbLoop off")});
		});

		It("turns every loop off in the same call on a ship reset, and the next tick restarts engine and wind", [this]()
		{
			FSKKBShipLoopInput Input = ViewInput();
			Input.bAfterburner = Input.bDrifting = Input.bHandbrake = Input.bSliding = Input.bComboLow = Input.bRiding = Input.bNearBoundary = Input.bAbsorbing = true;
			Sfx()->StepLoopsForTest(Input);
			Ids.Reset();
			Ship->OnReset.Broadcast();
			ExpectIds(TEXT("reset"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Ship.AfterburnerLoop off"),
				TEXT("Ship.DriftLoop off"), TEXT("Ship.BrakeLoop off"), TEXT("Contact.SlideLoop off"), TEXT("Score.ComboLowLoop off"),
				TEXT("Expressway.RideLoop off"), TEXT("Contact.BoundaryWarningLoop off"), TEXT("Cargo.AbsorbLoop off"), TEXT("Ship.Reset")});
			Sfx()->TickForTest();
			ExpectIds(TEXT("after reset"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
		});

		It("keeps the slide loop on for the release time after the last continuing contact", [this]()
		{
			const double Now = World->GetTimeSeconds();
			const float Release = USKKBSfxProfile::Get().Contact.SlideReleaseSeconds;
			TestFalse(TEXT("no contact yet"), Sfx()->IsSlidingAtForTest(Now));
			Contact(World->SpawnActor<AActor>(), 10.f, true);
			TestFalse(TEXT("a new impact is not a slide"), Sfx()->IsSlidingAtForTest(Now));
			Contact(World->SpawnActor<AActor>(), 10.f, false);
			TestTrue(TEXT("right after"), Sfx()->IsSlidingAtForTest(Now));
			TestTrue(TEXT("inside the release time"), Sfx()->IsSlidingAtForTest(Now + Release * 0.5));
			TestFalse(TEXT("after the release time"), Sfx()->IsSlidingAtForTest(Now + Release * 2.0));
			Ship->OnReset.Broadcast();
			TestFalse(TEXT("a reset ends the slide"), Sfx()->IsSlidingAtForTest(Now));
		});

		It("moves the engine loop's volume and pitch with the throttle", [this]()
		{
			FSKKBSfxLoop& Engine = Guard->Profile->Ship.EngineLoop;
			Engine.Sound = MakeWave(true);
			Engine.Volume = 0.8f;
			Engine.VolumeAtZero = 0.5f;
			Engine.PitchAtZero = 0.8f;
			Engine.PitchAtOne = 1.3f;
			TestEqual(TEXT("volume at zero"), SKKBSfx::LoopVolume(Engine, 0.f), 0.4f);
			TestEqual(TEXT("volume at one"), SKKBSfx::LoopVolume(Engine, 1.f), 0.8f);
			TestEqual(TEXT("volume above one is clamped"), SKKBSfx::LoopVolume(Engine, 3.f), 0.8f);
			TestEqual(TEXT("pitch at zero"), SKKBSfx::LoopPitch(Engine, 0.f), 0.8f);
			TestEqual(TEXT("pitch at one"), SKKBSfx::LoopPitch(Engine, 1.f), 1.3f);
			TestEqual(TEXT("pitch below zero is clamped"), SKKBSfx::LoopPitch(Engine, -1.f), 0.8f);

			FSKKBShipLoopInput Input = ViewInput();
			Sfx()->StepLoopsForTest(Input);
			const UAudioComponent* Component = Sfx()->GetLoopVoicesForTest().Engine.Component;
			if (!Component)
			{
				AddInfo(TEXT("no audio component in this test world: the drive is asserted through LoopVolume and LoopPitch"));
				return;
			}
			TestFalse(TEXT("a gameplay loop is not a UI sound"), Component->bIsUISound);
			TestEqual(TEXT("component volume at throttle 0"), Component->VolumeMultiplier, 0.4f);
			TestEqual(TEXT("component pitch at throttle 0"), Component->PitchMultiplier, 0.8f);
			Input.Throttle = 1.f;
			Sfx()->StepLoopsForTest(Input);
			TestEqual(TEXT("component volume at throttle 1"), Component->VolumeMultiplier, 0.8f);
			TestEqual(TEXT("component pitch at throttle 1"), Component->PitchMultiplier, 1.3f);
		});

		It("releases the audio components when a loop ends", [this]()
		{
			FillLoopSlots();
			FSKKBShipLoopInput Input = ViewInput();
			Input.bAfterburner = true;
			Sfx()->StepLoopsForTest(Input);
			const bool bHasComponent = Sfx()->GetLoopVoicesForTest().Engine.Component != nullptr;
			TestEqual(TEXT("afterburner component follows the engine component"), Sfx()->GetLoopVoicesForTest().Afterburner.Component != nullptr, bHasComponent);
			Sfx()->StepLoopsForTest(FSKKBShipLoopInput());
			TestNull(TEXT("engine component"), Sfx()->GetLoopVoicesForTest().Engine.Component.Get());
			TestNull(TEXT("afterburner component"), Sfx()->GetLoopVoicesForTest().Afterburner.Component.Get());
			TestFalse(TEXT("engine off"), Sfx()->GetLoopVoicesForTest().Engine.bOn);
		});

		It("turns every loop off and clears the voices when the ship ends play", [this]()
		{
			FillLoopSlots();
			USKKBShipSfxComponent* Component = Sfx();
			FSKKBShipLoopInput Input = ViewInput();
			Input.bAfterburner = Input.bDrifting = Input.bHandbrake = Input.bSliding = Input.bComboLow = Input.bRiding = Input.bNearBoundary = Input.bAbsorbing = true;
			Component->StepLoopsForTest(Input);
			Ids.Reset();
			Ship->Destroy();
			ExpectIds(TEXT("end play"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Ship.AfterburnerLoop off"),
				TEXT("Ship.DriftLoop off"), TEXT("Ship.BrakeLoop off"), TEXT("Contact.SlideLoop off"), TEXT("Score.ComboLowLoop off"),
				TEXT("Expressway.RideLoop off"), TEXT("Contact.BoundaryWarningLoop off"), TEXT("Cargo.AbsorbLoop off")});
			const FSKKBShipLoopVoices& Voices = Component->GetLoopVoicesForTest();
			TestFalse(TEXT("engine off"), Voices.Engine.bOn);
			TestNull(TEXT("engine component"), Voices.Engine.Component.Get());
			TestNull(TEXT("slide component"), Voices.Slide.Component.Get());
		});

		It("turns the loops off at the end of play without loading the SFX profile", [this]()
		{
			FillLoopSlots();
			Sfx()->StepLoopsForTest(ViewInput());
			Ids.Reset();
			TestEqual(TEXT("sync loads"), CountSyncLoadsWithProfileNotLoaded([this]() { Ship->Destroy(); }), 0);
			ExpectIds(TEXT("end play"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off")});
		});

		It("makes the loop requests with no sound and no profile in the settings, and creates no component", [this]()
		{
			TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, nullptr);
			FSKKBShipLoopInput Input = ViewInput();
			Input.bAfterburner = true;
			Sfx()->StepLoopsForTest(Input);
			Sfx()->StepLoopsForTest(FSKKBShipLoopInput());
			ExpectIds(TEXT("no profile"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("Ship.AfterburnerLoop on"),
				TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off"), TEXT("Ship.AfterburnerLoop off")});
			TestNull(TEXT("component"), Sfx()->GetLoopVoicesForTest().Engine.Component.Get());
		});

		It("requests a non-looping sound in a loop slot, does not play it and warns once", [this]()
		{
			Guard->Profile->Ship.EngineLoop.Sound = MakeWave(false);
			AddExpectedError(TEXT("does not loop"), EAutomationExpectedErrorFlags::Contains, 1);
			Sfx()->StepLoopsForTest(ViewInput());
			Sfx()->StepLoopsForTest(FSKKBShipLoopInput());
			Sfx()->StepLoopsForTest(ViewInput());
			ExpectIds(TEXT("non-looping"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("Ship.EngineLoop off"),
				TEXT("Ship.WindLoop off"), TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
			TestNull(TEXT("component"), Sfx()->GetLoopVoicesForTest().Engine.Component.Get());
		});

		It("starts engine and wind on the first tick and requests no one-shot", [this]()
		{
			Sfx()->TickForTest();
			ExpectIds(TEXT("first tick"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
			Sfx()->TickForTest();
			ExpectIds(TEXT("second tick"), {});
		});

		It("follows the view flow through the cached director", [this]()
		{
			AViewFlowDirector* Director = SpawnRunningFlow();
			Director->Snap(TEXT("main"));
			Sfx()->TickForTest();
			ExpectIds(TEXT("menu"), {});
			Director->Snap(TEXT("gameplay"));
			Sfx()->TickForTest();
			ExpectIds(TEXT("gameplay"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on")});
			Director->Snap(TEXT("main"));
			Sfx()->TickForTest();
			ExpectIds(TEXT("menu again"), {TEXT("Ship.EngineLoop off"), TEXT("Ship.WindLoop off")});
		});
	});

	Describe("world loops", [this]()
	{
		auto FillWorldSlots = [this]()
		{
			USKKBSfxProfile& Profile = *Guard->Profile;
			for (FSKKBSfxLoop* Slot : {&Profile.GateShot.GateHumLoop, &Profile.Expressway.GateHumLoop, &Profile.Environment.PlanetRingLoop,
					 &Profile.Environment.StarLoop, &Profile.Environment.SiteLoop})
			{
				Slot->Sound = MakeWave(true);
			}
		};
		auto SpawnExpresswayAt = [this](TArray<TObjectPtr<USKKBExpresswayTuning>>& Tunings)
		{
			return SKKBExpresswayTest::SpawnExpressway(World, FVector::ZeroVector, FVector(200000.0, 0.0, 0.0),
				SKKBExpresswayTest::MakeTuning(GetTransientPackage(), Tunings));
		};
		/** Spawns one source of each world loop after the ship; the planet has no ring. */
		auto SpawnEverySource = [this, SpawnExpresswayAt](TArray<TObjectPtr<USKKBExpresswayTuning>>& Tunings)
		{
			SpawnGate(FVector::ZeroVector);
			SpawnExpresswayAt(Tunings);
			SKKBScoreTest::SpawnScoreTestPlanet(World, FVector(0.0, 5000.0, 0.0), 100.f);
			SKKBScoreTest::SpawnScoreTestStar(World, FVector(0.0, 9000.0, 0.0), 100.f);
			return World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform(FVector(0.0, 0.0, 5000.0)));
		};
		const TArray<FString> EverySourceOnAndOff = {TEXT("GateShot.GateHumLoop on"), TEXT("Expressway.GateHumLoop on"), TEXT("Environment.StarLoop on"),
			TEXT("Environment.SiteLoop on"), TEXT("Environment.SiteDismissed"), TEXT("GateShot.GateHumLoop off"), TEXT("Expressway.GateHumLoop off"),
			TEXT("Environment.StarLoop off"), TEXT("Environment.SiteLoop off")};

		It("switches the gate hum for gates present at BeginPlay and gates spawned later, announcing the set once", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			AShootingGate* Early = SpawnGate(FVector::ZeroVector);
			SpawnShip();
			AShootingGate* Late = SpawnGate(FVector(1000.0, 0.0, 0.0));
			const FSKKBWorldLoops& Loops = Sfx()->GetWorldLoopsForTest();
			TestEqual(TEXT("both gates are sources"), Loops.ShootingGate.Sources.Num(), 2);
			Sfx()->StepWorldLoopsForTest(true);
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("on"), {TEXT("GateShot.GateHumLoop on")});
			for (const TPair<TWeakObjectPtr<USceneComponent>, FSKKBSfxLoopVoice>& Source : Loops.ShootingGate.Sources)
			{
				TestTrue(TEXT("each source is on"), Source.Value.bOn);
				if (const UAudioComponent* Component = Source.Value.Component)
				{
					TestEqual(TEXT("attached to its gate"), Component->GetAttachParent(), Source.Key.Get());
					TestEqual(TEXT("its sound"), Component->Sound.Get(), Guard->Profile->GateShot.GateHumLoop.Sound.Get());
					TestFalse(TEXT("not a UI sound"), Component->bIsUISound);
				}
			}
			Early->Destroy();
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("one gate left"), {});
			TestEqual(TEXT("destroyed gate leaves no entry"), Loops.ShootingGate.Sources.Num(), 1);
			Late->Destroy();
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("no gate left"), {TEXT("GateShot.GateHumLoop off")});
			TestEqual(TEXT("no entry"), Loops.ShootingGate.Sources.Num(), 0);
		});

		It("switches every loop off outside the gameplay view and on again inside it", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			SpawnShip();
			SpawnGate(FVector::ZeroVector);
			Sfx()->StepWorldLoopsForTest(true);
			Ids.Reset();
			Sfx()->StepWorldLoopsForTest(false);
			ExpectIds(TEXT("left"), {TEXT("GateShot.GateHumLoop off")});
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("back"), {TEXT("GateShot.GateHumLoop on")});
		});

		It("makes no world loop request while the view flow shows another view", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			AViewFlowDirector* Director = SpawnRunningFlow();
			SpawnShip();
			Director->Snap(TEXT("main"));
			SpawnGate(FVector::ZeroVector);
			Sfx()->TickForTest();
			ExpectIds(TEXT("menu"), {});
		});

		It("runs the expressway gate loop on both warp gates and the star loop on a star", [this, FillWorldSlots, SpawnExpresswayAt]()
		{
			FillWorldSlots();
			SpawnShip();
			TArray<TObjectPtr<USKKBExpresswayTuning>> Tunings;
			SpawnExpresswayAt(Tunings);
			SKKBScoreTest::SpawnScoreTestStar(World, FVector(0.0, 9000.0, 0.0), 100.f);
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("on"), {TEXT("Expressway.GateHumLoop on"), TEXT("Environment.StarLoop on")});
			TestEqual(TEXT("two warp gates"), Sfx()->GetWorldLoopsForTest().ExpresswayGate.Sources.Num(), 2);
			TestEqual(TEXT("one star"), Sfx()->GetWorldLoopsForTest().Star.Sources.Num(), 1);
		});

		It("starts no ring loop for a planet without a ring", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			SpawnShip();
			SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 100.f);
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("no ring"), {});
			TestEqual(TEXT("the planet is a source"), Sfx()->GetWorldLoopsForTest().PlanetRing.Sources.Num(), 1);
		});

		It("requests the dismissal sound and stops the site loop when a site is dismissed", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			SpawnShip();
			ADeliverySite* Site = World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform::Identity);
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("on"), {TEXT("Environment.SiteLoop on")});
			Site->Dismiss(EDeliverySiteDismissal::Success);
			ExpectIds(TEXT("dismissed"), {TEXT("Environment.SiteDismissed")});
			TestEqual(TEXT("no entry"), Sfx()->GetWorldLoopsForTest().Site.Sources.Num(), 0);
			Sfx()->StepWorldLoopsForTest(true);
			ExpectIds(TEXT("off"), {TEXT("Environment.SiteLoop off")});
		});

		It("requests every world loop with every slot empty and creates no sound or component", [this, SpawnEverySource, EverySourceOnAndOff]()
		{
			SpawnShip();
			TArray<TObjectPtr<USKKBExpresswayTuning>> Tunings;
			ADeliverySite* Site = SpawnEverySource(Tunings);
			Sfx()->StepWorldLoopsForTest(true);
			Site->Dismiss(EDeliverySiteDismissal::Dropped);
			Sfx()->StepWorldLoopsForTest(false);
			ExpectIds(TEXT("empty slots"), EverySourceOnAndOff);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
			for (const TPair<TWeakObjectPtr<USceneComponent>, FSKKBSfxLoopVoice>& Source : Sfx()->GetWorldLoopsForTest().ShootingGate.Sources)
			{
				TestNull(TEXT("no audio component"), Source.Value.Component.Get());
			}
		});

		It("requests every world loop with no profile in the settings", [this, SpawnEverySource, EverySourceOnAndOff]()
		{
			TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, nullptr);
			SpawnShip();
			TArray<TObjectPtr<USKKBExpresswayTuning>> Tunings;
			ADeliverySite* Site = SpawnEverySource(Tunings);
			Sfx()->StepWorldLoopsForTest(true);
			Site->Dismiss(EDeliverySiteDismissal::Dropped);
			Sfx()->StepWorldLoopsForTest(false);
			ExpectIds(TEXT("no profile"), EverySourceOnAndOff);
			TestEqual(TEXT("no sound started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});

		It("switches every world loop off and clears the sources when the ship ends play", [this, FillWorldSlots]()
		{
			FillWorldSlots();
			SpawnShip();
			SpawnGate(FVector::ZeroVector);
			USKKBShipSfxComponent* Component = Sfx();
			Component->StepWorldLoopsForTest(true);
			Ids.Reset();
			Ship->Destroy();
			ExpectIds(TEXT("end play"), {TEXT("GateShot.GateHumLoop off")});
			TestEqual(TEXT("no entry"), Component->GetWorldLoopsForTest().ShootingGate.Sources.Num(), 0);
		});
	});

	Describe("fog", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("records the first sample and requests enter and exit on the edges", [this]()
		{
			Sfx()->StepFogForTest(true);
			ExpectIds(TEXT("first sample inside"), {});
			Sfx()->StepFogForTest(true);
			ExpectIds(TEXT("still inside"), {});
			Sfx()->StepFogForTest(false);
			ExpectIds(TEXT("left"), {TEXT("Environment.FogExit")});
			Sfx()->StepFogForTest(false);
			ExpectIds(TEXT("still outside"), {});
			Sfx()->StepFogForTest(true);
			ExpectIds(TEXT("entered"), {TEXT("Environment.FogEnter")});
		});

		It("records the first sample outside without a sound", [this]()
		{
			Sfx()->StepFogForTest(false);
			ExpectIds(TEXT("first sample outside"), {});
		});

		It("treats the ship as inside while any fog area contains it", [this]()
		{
			TestFalse(TEXT("no area"), Sfx()->IsInsideAnyFogForTest(FVector::ZeroVector));
			ASeparatorFogArea* Area = World->SpawnActor<ASeparatorFogArea>(ASeparatorFogArea::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("fog area"), Area))
			{
				return;
			}
			TestTrue(TEXT("inside"), Sfx()->IsInsideAnyFogForTest(FVector::ZeroVector));
			TestFalse(TEXT("far away"), Sfx()->IsInsideAnyFogForTest(FVector(1.0e8, 0.0, 0.0)));
			Area->Destroy();
			TestFalse(TEXT("destroyed"), Sfx()->IsInsideAnyFogForTest(FVector::ZeroVector));
		});

		It("starts the fog loop without an enter sound when the ship starts inside a fog area", [this]()
		{
			ASeparatorFogArea* Area = World->SpawnActor<ASeparatorFogArea>(ASeparatorFogArea::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("fog area"), Area))
			{
				return;
			}
			Sfx()->TickForTest();
			ExpectIds(TEXT("first tick"), {TEXT("Ship.EngineLoop on"), TEXT("Ship.WindLoop on"), TEXT("Environment.FogLoop on")});
			Area->Destroy();
			Sfx()->TickForTest();
			ExpectIds(TEXT("area gone"), {TEXT("Environment.FogExit"), TEXT("Environment.FogLoop off")});
		});

		It("makes no fog request outside the gameplay view", [this]()
		{
			Sfx()->StepFogForTest(false);
			AViewFlowDirector* Director = SpawnRunningFlow();
			Director->Snap(TEXT("main"));
			Sfx()->StepFogForTest(true);
			ExpectIds(TEXT("menu"), {});
		});
	});

	Describe("one-shot frame guard", [this]()
	{
		BeforeEach([this]() { SpawnShip(); });

		It("starts the same Id once per frame but requests it every time", [this]()
		{
			Guard->Profile->Ship.AfterburnerOn.Sound = MakeWave(false);
			Guard->Profile->Ship.AfterburnerOff.Sound = MakeWave(false);
			Ship->OnAfterburnerChanged.Broadcast(true);
			Ship->OnAfterburnerChanged.Broadcast(true);
			ExpectIds(TEXT("same Id twice"), {TEXT("Ship.AfterburnerOn"), TEXT("Ship.AfterburnerOn")});
			TestEqual(TEXT("one sound started"), SKKBSfx::StartedSoundCountForTest(), 1);
			Ship->OnAfterburnerChanged.Broadcast(false);
			TestEqual(TEXT("another Id starts"), SKKBSfx::StartedSoundCountForTest(), 2);
		});

		It("starts no sound for an empty slot", [this]()
		{
			Ship->OnAfterburnerChanged.Broadcast(true);
			TestEqual(TEXT("nothing started"), SKKBSfx::StartedSoundCountForTest(), 0);
		});
	});

	Describe("view gate", [this]()
	{
		It("is open in a world without a game state", [this]()
		{
			SpawnShip();
			TestTrue(TEXT("no game state"), SKKBSfx::IsInGameplayView(Ship));
		});

		It("is open when the game state has no running flow", [this]()
		{
			World->SetGameState(World->SpawnActor<ASKKBGameState>());
			SpawnShip();
			TestTrue(TEXT("no flow"), SKKBSfx::IsInGameplayView(Ship));
		});

		It("is shut while the flow's target view is not the gameplay view", [this]()
		{
			AViewFlowDirector* Director = SpawnRunningFlow();
			SpawnShip();
			Director->Snap(TEXT("main"));
			TestFalse(TEXT("main view"), SKKBSfx::IsInGameplayView(Ship));
			Ship->OnAfterburnerChanged.Broadcast(true);
			ExpectIds(TEXT("menu"), {});
		});

		It("is open while the flow's target view is the gameplay view", [this]()
		{
			AViewFlowDirector* Director = SpawnRunningFlow();
			SpawnShip();
			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("gameplay view"), SKKBSfx::IsInGameplayView(Ship));
			Ship->OnAfterburnerChanged.Broadcast(true);
			ExpectIds(TEXT("gameplay"), {TEXT("Ship.AfterburnerOn")});
		});
	});

	Describe("Hud sounds", [this]()
	{
		It("requests the Id of a sound played by the HUD, also for an empty slot", [this]()
		{
			SKKBHudSfx::Play(World, EHudSound::RoundIntroTitleSlamStart);
			SKKBHudSfx::Play(World, EHudSound::SettleGhostLand);
			ExpectIds(TEXT("hud"), {TEXT("Hud.RoundIntroTitleSlamStart"), TEXT("Hud.SettleGhostLand")});
		});

		It("gives every sound the Id of the slot with its own name", [this]()
		{
			const TPair<EHudSound, const TCHAR*> Expected[] = {
				{EHudSound::RoundIntroTitleSlamStart, TEXT("Hud.RoundIntroTitleSlamStart")},
				{EHudSound::RoundIntroTitleSlamLand, TEXT("Hud.RoundIntroTitleSlamLand")},
				{EHudSound::RoundEndTitleSlamStart, TEXT("Hud.RoundEndTitleSlamStart")},
				{EHudSound::RoundEndTitleSlamLand, TEXT("Hud.RoundEndTitleSlamLand")},
				{EHudSound::RoundEndCardLand, TEXT("Hud.RoundEndCardLand")},
				{EHudSound::RoundEndStampLand, TEXT("Hud.RoundEndStampLand")},
				{EHudSound::SettleGhostLand, TEXT("Hud.SettleGhostLand")},
				{EHudSound::ToastShow, TEXT("Hud.ToastShow")},
			};
			for (const TPair<EHudSound, const TCHAR*>& Pair : Expected)
			{
				TestEqual(Pair.Value, SKKBHudSfx::FindSlot(*Guard->Profile, Pair.Key).Id, FName(Pair.Value));
			}
		});

		It("returns a filled specific slot itself", [this]()
		{
			FSKKBHudSfx& Hud = Guard->Profile->Hud;
			Hud.RoundEndTitleSlamLand.Sound = MakeWave(false);
			Hud.SlamLand.Sound = MakeWave(false);
			TestTrue(TEXT("own slot"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundEndTitleSlamLand).Slot == &Hud.RoundEndTitleSlamLand);
		});

		It("falls back to the general slot and keeps the Id of the own slot", [this]()
		{
			FSKKBHudSfx& Hud = Guard->Profile->Hud;
			Hud.SlamLand.Sound = MakeWave(false);
			const FSKKBHudSfxSlot Found = SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundEndTitleSlamLand);
			TestTrue(TEXT("general slot"), &Found.Slot == &Hud.SlamLand);
			TestEqual(TEXT("own Id"), Found.Id, FName(TEXT("Hud.RoundEndTitleSlamLand")));
		});

		It("never lets a start sound fall back to a land slot", [this]()
		{
			FSKKBHudSfx& Hud = Guard->Profile->Hud;
			Hud.SlamLand.Sound = MakeWave(false);
			TestTrue(TEXT("intro start"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundIntroTitleSlamStart).Slot == &Hud.RoundIntroTitleSlamStart);
			TestTrue(TEXT("end start"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundEndTitleSlamStart).Slot == &Hud.RoundEndTitleSlamStart);
		});

		It("gives the settle ghost landing no fallback", [this]()
		{
			FSKKBHudSfx& Hud = Guard->Profile->Hud;
			Hud.SlamStart.Sound = MakeWave(false);
			Hud.SlamLand.Sound = MakeWave(false);
			TestTrue(TEXT("own empty slot"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::SettleGhostLand).Slot == &Hud.SettleGhostLand);
		});

		It("gives a sound it does not know an empty slot", [this]()
		{
			Guard->Profile->Hud.SlamStart.Sound = MakeWave(false);
			const FSKKBHudSfxSlot Found = SKKBHudSfx::FindSlot(*Guard->Profile, static_cast<EHudSound>(255));
			TestNull(TEXT("no sound"), Found.Slot.Sound.Get());
			TestEqual(TEXT("no Id"), Found.Id, FName());
		});

		It("returns the own slot of every sound when all slots are empty", [this]()
		{
			FSKKBHudSfx& Hud = Guard->Profile->Hud;
			TestTrue(TEXT("round intro title"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundIntroTitleSlamStart).Slot == &Hud.RoundIntroTitleSlamStart);
			TestTrue(TEXT("round end title land"), &SKKBHudSfx::FindSlot(*Guard->Profile, EHudSound::RoundEndTitleSlamLand).Slot == &Hud.RoundEndTitleSlamLand);
		});

		It("counts only a one-shot wave as the cue that replaces the toast sound", [this]()
		{
			FSKKBSfx& Upgrade = Guard->Profile->Reward.Upgrade;
			TestFalse(TEXT("empty"), Upgrade.CanPlayOneShot());
			Upgrade.Sound = MakeWave(true);
			TestFalse(TEXT("looping"), Upgrade.CanPlayOneShot());
			Upgrade.Sound = MakeWave(false);
			TestTrue(TEXT("one-shot"), Upgrade.CanPlayOneShot());
		});
	});

	Describe("class defaults", [this]()
	{
		It("leaves the gameplay slots of the candidate sounds empty", [this]()
		{
			const USKKBSfxProfile* Profile = GetDefault<USKKBSfxProfile>();
			TestTrue(TEXT("DriftChargeStart"), Profile->Ship.DriftChargeStart.Sound == nullptr);
			TestTrue(TEXT("DriftChargeLoop"), Profile->Ship.DriftChargeLoop.Sound == nullptr);
			TestTrue(TEXT("DriftChargeLevelUp"), Profile->Ship.DriftChargeLevelUp.Sound == nullptr);
			TestTrue(TEXT("DriftChargeMax"), Profile->Ship.DriftChargeMax.Sound == nullptr);
			TestTrue(TEXT("DriftChargeEnd"), Profile->Ship.DriftChargeEnd.Sound == nullptr);
			TestTrue(TEXT("FoodSpill"), Profile->Cargo.FoodSpill.Sound == nullptr);
			TestTrue(TEXT("FoodLeakLoop"), Profile->Cargo.FoodLeakLoop.Sound == nullptr);
			TestTrue(TEXT("FrozenFrostLoop"), Profile->Cargo.FrozenFrostLoop.Sound == nullptr);
			TestTrue(TEXT("ExpressExpired"), Profile->Cargo.ExpressExpired.Sound == nullptr);
			TestTrue(TEXT("BubbleForm"), Profile->GateShot.BubbleForm.Sound == nullptr);
			TestTrue(TEXT("BubblePop"), Profile->GateShot.BubblePop.Sound == nullptr);
			TestTrue(TEXT("Capture"), Profile->GateShot.Capture.Sound == nullptr);
			TestTrue(TEXT("Impact"), Profile->GateShot.Impact.Sound == nullptr);
		});
	});

#if WITH_EDITOR
	Describe("data validation", [this]()
	{
		It("accepts the empty profile", [this]()
		{
			FDataValidationContext Context;
			TestEqual(TEXT("empty"), static_cast<int32>(Guard->Profile->IsDataValid(Context)), static_cast<int32>(EDataValidationResult::Valid));
		});

		It("names a looping sound in a one-shot slot and a non-looping sound in a loop slot", [this]()
		{
			Guard->Profile->Ship.AfterburnerOn.Sound = MakeWave(true);
			Guard->Profile->Ship.EngineLoop.Sound = MakeWave(false);
			FSKKBCargoTypeSfx& Frozen = Guard->Profile->CargoTypes.Add(DeliveryTags::CargoTypeFrozen);
			Frozen.Failed.Sound = MakeWave(true);

			FDataValidationContext Context;
			TestEqual(TEXT("invalid"), static_cast<int32>(Guard->Profile->IsDataValid(Context)), static_cast<int32>(EDataValidationResult::Invalid));
			FString Messages;
			for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
			{
				Messages += Issue.Message.ToString() + TEXT("\n");
			}
			TestTrue(TEXT("one-shot slot named"), Messages.Contains(TEXT("Ship.AfterburnerOn")));
			TestTrue(TEXT("loop slot named"), Messages.Contains(TEXT("Ship.EngineLoop")));
			TestTrue(TEXT("map slot named"), Messages.Contains(TEXT("Failed")));
		});
	});
#endif
}

#endif
