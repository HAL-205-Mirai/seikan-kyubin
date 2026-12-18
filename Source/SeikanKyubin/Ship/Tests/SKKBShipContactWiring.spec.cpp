#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SKKBShipContactCallback.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/Tests/SKKBPlanetContactTestListener.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "Stellar/Planet.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "World/WorldBoundaryActor.h"

// The planet contact wiring in a bare world, which runs no async physics: the physics side is driven by hand
// (FSKKBShipContactCallback::StepParticle_Internal after ApplyProducerInputForTest) and the game side through the
// ship's own Tick and pre-tick handler.
BEGIN_DEFINE_SPEC(FSKKBShipContactWiringSpec, "SKKB.Ship.ContactWiring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* SphereMesh = nullptr;
	UStaticMesh* ShipCollision = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
	FSKKBShipTempTunings TempTunings;
	TArray<TObjectPtr<USKKBExpresswayTuning>> TempExpresswayTunings;
	USKKBPlanetContactTestListener* Listener = nullptr;

	// The fixture values the physics-side cases use; the feel numbers are the case's own, not the C++ defaults.
	const PlanetContactMath::FParams Params{.5, .9, 200, 1000, 1.5};
	static constexpr double StepS = 1.0 / 120.0;

	APlanet* SpawnPlanet(const FVector& Location)
	{
		const FTransform Transform(Location);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Transform);
		PlanetVisual->ApplyTo(*Planet);
		FPlanetSpawnParams SpawnParams;
		SpawnParams.CollisionScale = 1.5f;
		Planet->InitializeFromSystem(SpawnParams);
		Planet->FinishSpawning(Transform);
		Planet->DispatchBeginPlay();
		return Planet;
	}

	// The ship, with BodyMesh on its body before construction: the way the placed ship of the pawn spec gets the 1 m
	// collision sphere. A null mesh leaves the body bare.
	ASKKBShipPawn* SpawnShip(UStaticMesh* BodyMesh, const FVector& Where = FVector::ZeroVector)
	{
		USKKBShipTuning* Tuning = TempTunings.Make(TEXT("WiringTuning"));
		ASKKBShipPawn* Ship = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(Where));
		if (!Ship || !Tuning)
		{
			return nullptr;
		}
		if (BodyMesh)
		{
			Ship->GetBody()->SetStaticMesh(BodyMesh);
		}
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform(Where));
		Ship->DispatchBeginPlay();
		return Ship;
	}

	// AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual.
	void TickShip(ASKKBShipPawn* Ship, float Dt = 1.0f / 60.0f)
	{
		static_cast<AActor*>(Ship)->Tick(Dt);
	}

	// What the engine does inside StartPhysics, before it submits the advance.
	void BroadcastPreTick(float Dt)
	{
		FPhysScene_Chaos* Scene = static_cast<FPhysScene_Chaos*>(World->GetPhysicsScene());
		if (Scene)
		{
			Scene->OnPhysScenePreTick.Broadcast(Scene, Dt);
		}
	}

	static PlanetContactMath::FContact MakeContact(uint32 Token)
	{
		PlanetContactMath::FContact Contact;
		Contact.Token = Token;
		Contact.ApproachSpeedCmS = 500.0;
		Contact.bNewImpact = true;
		return Contact;
	}

	// A ship sphere that moves toward a planet at the origin: its centre starts GapCm above the planet's surface.
	static SKKBShipContact::FParticle MakeParticleOnApproach(const SKKBShipContact::FShipSphere& Sphere,
		double PlanetRadiusCm, double GapCm, double Speed)
	{
		SKKBShipContact::FParticle Particle{};
		Particle.R = Particle.Q = FQuat::Identity;
		const FVector Centre(PlanetRadiusCm + Sphere.RadiusCm + GapCm, 0.0, 0.0);
		Particle.X = Centre - Sphere.Offset;
		Particle.V = FVector(-Speed, 0.0, 0.0);
		Particle.P = Particle.X + Particle.V * StepS;
		return Particle;
	}

	// A one-body snapshot: the planet at the origin, at rest, sampled at SampleTime.
	static SKKBShipContact::FSnapshot MakeSnapshot(uint32 Token, double RadiusCm, double SampleTime)
	{
		SKKBShipContact::FSnapshot Snapshot;
		Snapshot.SampleTime = SampleTime;
		Snapshot.Bodies.Add({Token, FVector::ZeroVector, FVector::ZeroVector, RadiusCm});
		return Snapshot;
	}

	void SetConsoleVariable(const TCHAR* Name, int32 Value)
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		if (TestNotNull(*FString::Printf(TEXT("console variable %s"), Name), Variable))
		{
			Variable->Set(Value, ECVF_SetByCode);
		}
	}
END_DEFINE_SPEC(FSKKBShipContactWiringSpec)

void FSKKBShipContactWiringSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		ShipCollision = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ship/SM_SKKBShipCollision.SM_SKKBShipCollision"));
		TestNotNull(TEXT("engine sphere fixture"), SphereMesh);
		TestNotNull(TEXT("the 1 m ship collision sphere (run git lfs pull)"), ShipCollision);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(SphereMesh);
		Listener = NewObject<USKKBPlanetContactTestListener>(GetTransientPackage());
		Listener->AddToRoot();
	});

	AfterEach([this]()
	{
		if (Listener)
		{
			Listener->OnContactHook = nullptr;
			Listener->RemoveFromRoot();
			Listener = nullptr;
		}
		TempTunings.DiscardAll();
		for (USKKBExpresswayTuning* Tuning : TempExpresswayTunings)
		{
			Tuning->MarkAsGarbage();
		}
		TempExpresswayTunings.Reset();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		PlanetVisual.Reset();
		SphereMesh = nullptr;
		ShipCollision = nullptr;
	});

	It("the ship sets its sphere without a boundary actor", [this]()
	{
		if (!ShipCollision) return;
		bool bHasBoundaryActor = false;
		for (AWorldBoundaryActor* Boundary : TActorRange<AWorldBoundaryActor>(World))
		{
			bHasBoundaryActor = Boundary != nullptr;
		}
		TestFalse(TEXT("the world has no boundary actor"), bHasBoundaryActor);
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		TestTrue(TEXT("the callback has the ship's physics object"), Callback->GetShipObject() != nullptr);
		const double RadiusCm = static_cast<double>(Ship->GetShipNumbers()->CollisionRadiusM) * 100.0;
		TestEqual(TEXT("the sphere radius is the collision radius in cm"), Callback->GetShipSphere().RadiusCm, RadiusCm, 1e-2);
		const UBodySetup* Setup = ShipCollision->GetBodySetup();
		if (TestTrue(TEXT("the collision mesh has one sphere"), Setup && Setup->AggGeom.SphereElems.Num() == 1))
		{
			const FVector ExpectedOffset = Setup->AggGeom.SphereElems[0].Center * Ship->GetBody()->GetComponentScale().X;
			TestTrue(TEXT("the sphere offset is the mesh sphere's centre, scaled"), Callback->GetShipSphere().Offset.Equals(ExpectedOffset, 1e-2));
		}
		TestFalse(TEXT("there is still no boundary"), Callback->HasBoundary());
	});

	It("a relocation inside OnContact stops the rest of the batch", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* First = SpawnPlanet(FVector(100000, 0, 0));
		APlanet* Second = SpawnPlanet(FVector(200000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		BroadcastPreTick(0.05f);
		const uint32 FirstToken = Ship->GetPlanetContactTokenForTest(First);
		const uint32 SecondToken = Ship->GetPlanetContactTokenForTest(Second);
		if (!TestTrue(TEXT("the pre-tick handler gave both planets a token"), FirstToken != 0 && SecondToken != 0 && FirstToken != SecondToken)) return;

		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);
		Listener->OnContactHook = [Ship](const FFlightContactEvent&) { Ship->ResetTo(FTransform(FVector(5000, 0, 0))); };
		const uint32 OldGeneration = Ship->GetContactGenerationForTest();
		Ship->PushPlanetContactsForTest({MakeContact(FirstToken), MakeContact(SecondToken)}, OldGeneration);
		TickShip(Ship);

		TestEqual(TEXT("exactly one OnContact arrived"), Listener->ContactCount, 1);
		TestTrue(TEXT("it was the first body's"), Listener->LastContact.OtherActor.Get() == First);
		TestTrue(TEXT("the relocation made a new contact generation"), Ship->GetContactGenerationForTest() != OldGeneration);

		// A contact solved before the reset, arriving after it, is never delivered.
		Ship->PushPlanetContactsForTest({MakeContact(SecondToken)}, OldGeneration);
		TickShip(Ship);
		TestEqual(TEXT("a contact of the old generation is dropped"), Listener->ContactCount, 1);

		// Control: a contact of the new generation is delivered.
		Listener->OnContactHook = nullptr;
		Ship->PushPlanetContactsForTest({MakeContact(SecondToken)}, Ship->GetContactGenerationForTest());
		TickShip(Ship);
		TestEqual(TEXT("a contact of the current generation arrives"), Listener->ContactCount, 2);
		TestTrue(TEXT("it was the second body's"), Listener->LastContact.OtherActor.Get() == Second);
	});

	It("a handler that ends the ship's play ends the batch", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* First = SpawnPlanet(FVector(100000, 0, 0));
		APlanet* Second = SpawnPlanet(FVector(200000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		BroadcastPreTick(0.05f);
		const uint32 FirstToken = Ship->GetPlanetContactTokenForTest(First);
		const uint32 SecondToken = Ship->GetPlanetContactTokenForTest(Second);
		if (!TestTrue(TEXT("both planets have a token"), FirstToken != 0 && SecondToken != 0)) return;

		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);
		UWorld* TestWorld = World;
		Listener->OnContactHook = [Ship, TestWorld](const FFlightContactEvent&) { TestWorld->DestroyActor(Ship); };
		Ship->PushPlanetContactsForTest({MakeContact(FirstToken), MakeContact(SecondToken)}, Ship->GetContactGenerationForTest());
		TickShip(Ship);
		TestEqual(TEXT("the contacts after the one that ended the ship's play are not delivered"), Listener->ContactCount, 1);
	});

	It("a handler that destroys the next event's body skips that event", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* First = SpawnPlanet(FVector(100000, 0, 0));
		APlanet* Second = SpawnPlanet(FVector(200000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		BroadcastPreTick(0.05f);
		const uint32 FirstToken = Ship->GetPlanetContactTokenForTest(First);
		const uint32 SecondToken = Ship->GetPlanetContactTokenForTest(Second);
		if (!TestTrue(TEXT("both planets have a token"), FirstToken != 0 && SecondToken != 0 && FirstToken != SecondToken)) return;

		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);
		// Both events are resolved before the first handler runs; the handler of whichever comes first destroys the other body.
		AActor* Destroyed = nullptr;
		UWorld* TestWorld = World;
		Listener->OnContactHook = [&Destroyed, TestWorld, First, Second](const FFlightContactEvent& Event)
		{
			if (!Destroyed)
			{
				Destroyed = Event.OtherActor.Get() == First ? static_cast<AActor*>(Second) : static_cast<AActor*>(First);
				TestWorld->DestroyActor(Destroyed);
			}
		};
		const uint32 OldGeneration = Ship->GetContactGenerationForTest();
		Ship->PushPlanetContactsForTest({MakeContact(FirstToken), MakeContact(SecondToken)}, OldGeneration);
		TickShip(Ship);

		TestNotNull(TEXT("the handler destroyed a body"), Destroyed);
		TestEqual(TEXT("the event of the destroyed body is not delivered: exactly one OnContact arrived"), Listener->ContactCount, 1);
		TestTrue(TEXT("the delivered event is not the destroyed body's"), Listener->LastContact.OtherActor.Get() != Destroyed);
		TestEqual(TEXT("the ship was not relocated"), Ship->GetContactGenerationForTest(), OldGeneration);
		Listener->OnContactHook = nullptr; // it holds a reference to a local
	});

	It("a stale generation is dropped", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* Planet = SpawnPlanet(FVector(100000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		BroadcastPreTick(0.05f);
		const uint32 Token = Ship->GetPlanetContactTokenForTest(Planet);
		if (!TestTrue(TEXT("the planet has a token"), Token != 0)) return;
		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);

		Callback->InvalidateContacts();
		const uint32 Current = Ship->GetContactGenerationForTest();
		Ship->PushPlanetContactsForTest({MakeContact(Token)}, Current - 1);
		TickShip(Ship);
		TestEqual(TEXT("a contact one generation behind is dropped"), Listener->ContactCount, 0);
		Ship->PushPlanetContactsForTest({MakeContact(Token)}, Current + 1);
		TickShip(Ship);
		TestEqual(TEXT("a contact from a generation that does not exist is dropped"), Listener->ContactCount, 0);
		Ship->PushPlanetContactsForTest({MakeContact(Token)}, Current);
		TickShip(Ship);
		TestEqual(TEXT("the current generation is delivered"), Listener->ContactCount, 1);
	});

	It("the ship does not change the contact generation by ticking", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		const uint32 Generation = Ship->GetContactGenerationForTest();
		for (int32 Frame = 0; Frame < 3; ++Frame)
		{
			BroadcastPreTick(1.0f / 60.0f);
			TickShip(Ship);
		}
		TestEqual(TEXT("a tick that changes nothing keeps the generation, or the body memories would be cleared every frame"),
			Ship->GetContactGenerationForTest(), Generation);
	});

	It("a new generation clears the body memories", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		constexpr uint32 Token = 7;
		constexpr double PlanetRadiusCm = 1000.0;
		Callback->SetBodies(Params, MakeSnapshot(Token, PlanetRadiusCm, 1.0), true);
		Callback->ApplyProducerInputForTest();

		// A head-on hit: a new impact that bounces, and the body's memory is unarmed with its cooldown running.
		SKKBShipContact::FParticle Hit = MakeParticleOnApproach(Sphere, PlanetRadiusCm, 5.0, 1000.0);
		SKKBShipContact::FStepResult Result = Callback->StepParticle_Internal(Hit, 1.0, StepS);
		if (!TestEqual(TEXT("the hit touches the planet"), Result.Contacts.Num(), 1)) return;
		TestTrue(TEXT("the first touch is a new impact"), Result.Contacts[0].bNewImpact);
		TestTrue(TEXT("it bounces"), Result.Contacts[0].bBounced);
		const PlanetContactMath::FBodyMemory* Memory = Callback->GetMemoriesForTest().Find(Token);
		if (!TestNotNull(TEXT("the planet has a memory"), Memory)) return;
		TestFalse(TEXT("the memory is unarmed after the hit"), Memory->bArmed);

		// Control: with the memory kept, the next touch inside the cooldown is a continuing touch and does not bounce.
		SKKBShipContact::FParticle Again = MakeParticleOnApproach(Sphere, PlanetRadiusCm, 5.0, 1000.0);
		Result = Callback->StepParticle_Internal(Again, 1.0 + StepS, StepS);
		if (!TestEqual(TEXT("the second touch is reported"), Result.Contacts.Num(), 1)) return;
		TestFalse(TEXT("with the memory kept it is not a new impact"), Result.Contacts[0].bNewImpact);
		TestFalse(TEXT("and it does not bounce"), Result.Contacts[0].bBounced);

		// A new generation: the physics side clears the memories when it applies the input.
		const uint32 Before = Callback->GetPhysicsGeneration();
		Callback->InvalidateContacts();
		Callback->ApplyProducerInputForTest();
		TestTrue(TEXT("the physics side applied the new generation"), Callback->GetPhysicsGeneration() != Before);
		TestEqual(TEXT("the memories are cleared"), Callback->GetMemoriesForTest().Num(), 0);

		SKKBShipContact::FParticle Third = MakeParticleOnApproach(Sphere, PlanetRadiusCm, 5.0, 1000.0);
		Result = Callback->StepParticle_Internal(Third, 1.0 + 2 * StepS, StepS);
		if (!TestEqual(TEXT("the third touch is reported"), Result.Contacts.Num(), 1)) return;
		TestTrue(TEXT("inside the old cooldown it is a new impact"), Result.Contacts[0].bNewImpact);
		TestTrue(TEXT("and it bounces"), Result.Contacts[0].bBounced);
	});

	It("a contact is tagged with the generation it was solved under", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		Callback->SetBodies(Params, MakeSnapshot(7, 1000.0, 1.0), true);
		Callback->ApplyProducerInputForTest();

		TArray<PlanetContactMath::FContact> Consumed;
		SKKBShipContact::FParticle Hit = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		Callback->StepParticle_Internal(Hit, 1.0, StepS);
		Callback->ConsumePlanetContacts(Consumed);
		TestEqual(TEXT("a contact of the current generation is consumed"), Consumed.Num(), 1);

		// The game side moves on while the physics side still solves under the old generation.
		Callback->InvalidateContacts();
		SKKBShipContact::FParticle Late = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		const SKKBShipContact::FStepResult Result = Callback->StepParticle_Internal(Late, 1.0 + StepS, StepS);
		TestEqual(TEXT("the late step still touches the planet"), Result.Contacts.Num(), 1);
		Callback->ConsumePlanetContacts(Consumed);
		TestEqual(TEXT("its contact carries the old generation and is dropped"), Consumed.Num(), 0);

		// Once the physics side applies the new generation its contacts are delivered again.
		Callback->ApplyProducerInputForTest();
		SKKBShipContact::FParticle Next = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		Callback->StepParticle_Internal(Next, 1.0 + 2 * StepS, StepS);
		Callback->ConsumePlanetContacts(Consumed);
		TestEqual(TEXT("a contact under the new generation is consumed"), Consumed.Num(), 1);
	});

	It("a full planet queue drops a stale record first, then the oldest continuing touch, then the oldest", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const uint32 Current = Ship->GetContactGenerationForTest();
		const auto Push = [&](uint32 FirstToken, uint32 Count, uint32 Generation, bool bNewImpact)
		{
			TArray<PlanetContactMath::FContact> Contacts;
			for (uint32 Index = 0; Index < Count; ++Index)
			{
				PlanetContactMath::FContact Contact = MakeContact(FirstToken + Index);
				Contact.bNewImpact = bNewImpact;
				Contacts.Add(Contact);
			}
			Ship->PushPlanetContactsForTest(Contacts, Generation);
		};
		TArray<PlanetContactMath::FContact> Consumed;

		// All continuing: the oldest go first.
		Push(1, 40, Current, false);
		Callback->ConsumePlanetContacts(Consumed);
		if (TestEqual(TEXT("32 contacts are kept"), Consumed.Num(), 32))
		{
			TestEqual(TEXT("the oldest eight were dropped"), Consumed[0].Token, 9u);
			TestEqual(TEXT("the newest is kept"), Consumed.Last().Token, 40u);
		}

		// Stale records go before any current one, even older ones: 5 current, then 10 stale, then 25 current.
		Push(101, 5, Current, false);
		Push(201, 10, Current - 1, false);
		Push(301, 25, Current, false);
		Callback->ConsumePlanetContacts(Consumed);
		if (TestEqual(TEXT("every current contact was kept"), Consumed.Num(), 30))
		{
			TestEqual(TEXT("the oldest current one is kept"), Consumed[0].Token, 101u);
			TestEqual(TEXT("the newest is kept"), Consumed.Last().Token, 325u);
		}

		// Only new impacts in the queue: the oldest of them goes.
		Push(401, 33, Current, true);
		Callback->ConsumePlanetContacts(Consumed);
		if (TestEqual(TEXT("32 new impacts are kept"), Consumed.Num(), 32))
		{
			TestEqual(TEXT("the oldest new impact went"), Consumed[0].Token, 402u);
			TestEqual(TEXT("the newest is kept"), Consumed.Last().Token, 433u);
		}

		// Only current new impacts in the queue, and a continuing touch arrives: the incoming record is the one dropped.
		Push(501, 32, Current, true);
		Push(601, 1, Current, false);
		Callback->ConsumePlanetContacts(Consumed);
		if (TestEqual(TEXT("32 new impacts are kept when a continuing touch arrives"), Consumed.Num(), 32))
		{
			TestEqual(TEXT("the oldest new impact stayed"), Consumed[0].Token, 501u);
			TestEqual(TEXT("the newest new impact stayed"), Consumed.Last().Token, 532u);
			TestTrue(TEXT("the incoming continuing touch was dropped"), !Consumed.ContainsByPredicate(
				[](const PlanetContactMath::FContact& Contact) { return Contact.Token == 601u; }));
			TestTrue(TEXT("every kept record is a new impact"), !Consumed.ContainsByPredicate(
				[](const PlanetContactMath::FContact& Contact) { return !Contact.bNewImpact; }));
		}

		// A new impact still replaces the oldest new impact in the same full queue.
		Push(701, 32, Current, true);
		Push(801, 1, Current, true);
		Callback->ConsumePlanetContacts(Consumed);
		if (TestEqual(TEXT("32 new impacts are kept when another new impact arrives"), Consumed.Num(), 32))
		{
			TestEqual(TEXT("the oldest new impact went"), Consumed[0].Token, 702u);
			TestEqual(TEXT("the incoming new impact is the newest"), Consumed.Last().Token, 801u);
		}
	});

	It("a full queue never drops a new impact", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* Planet = SpawnPlanet(FVector(100000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		BroadcastPreTick(0.05f);
		const uint32 Token = Ship->GetPlanetContactTokenForTest(Planet);
		if (!TestTrue(TEXT("the planet has a token"), Token != 0)) return;
		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);

		// The physics side: a hit, then 60 physics steps of continuing touch before the game thread looks (a hitch of
		// half a second at 120 Hz). The queue holds 32.
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		Callback->SetBodies(Params, MakeSnapshot(Token, 1000.0, 1.0), true);
		Callback->ApplyProducerInputForTest();
		SKKBShipContact::FParticle Hit = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		const SKKBShipContact::FStepResult First = Callback->StepParticle_Internal(Hit, 1.0, StepS);
		if (!TestTrue(TEXT("the first touch is a new impact"), First.Contacts.Num() == 1 && First.Contacts[0].bNewImpact)) return;
		for (int32 Step = 1; Step <= 60; ++Step)
		{
			SKKBShipContact::FParticle Pressed = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
			const SKKBShipContact::FStepResult Result = Callback->StepParticle_Internal(Pressed, 1.0 + Step * StepS, StepS);
			if (!TestTrue(TEXT("a pressed step is a continuing touch"), Result.Contacts.Num() == 1 && !Result.Contacts[0].bNewImpact)) return;
		}
		TickShip(Ship);
		TestEqual(TEXT("one event reached OnContact"), Listener->ContactCount, 1);
		TestTrue(TEXT("and it is the new impact"), Listener->LastContact.bNewImpact);
		TestTrue(TEXT("of the planet"), Listener->LastContact.OtherActor.Get() == Planet);

		// The same through the seam: one new impact first, then 40 continuing records.
		TArray<PlanetContactMath::FContact> Contacts;
		Contacts.Add(MakeContact(Token));
		for (int32 Index = 0; Index < 40; ++Index)
		{
			PlanetContactMath::FContact Continuing = MakeContact(Token);
			Continuing.bNewImpact = false;
			Continuing.ApproachSpeedCmS = 900.0;
			Contacts.Add(Continuing);
		}
		Ship->PushPlanetContactsForTest(Contacts, Ship->GetContactGenerationForTest());
		TickShip(Ship);
		TestEqual(TEXT("the seam's batch gives one more event"), Listener->ContactCount, 2);
		TestTrue(TEXT("it is a new impact too, not the faster continuing one"), Listener->LastContact.bNewImpact);
	});

	It("the boundary queue keeps at most 32 contacts, drops the oldest and stamps them with the step start", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Extent = 20000.0;
		Callback->SetBoundary(Boundary);
		Callback->SetBodies(Params, SKKBShipContact::FSnapshot(), true);
		Callback->ApplyProducerInputForTest();

		// Each pair of steps is one boundary touch: well inside re-arms the contact, just outside makes it.
		const auto AtCentre = [&Sphere](double X)
		{
			SKKBShipContact::FParticle Particle{};
			Particle.R = Particle.Q = FQuat::Identity;
			Particle.X = Particle.P = FVector(X, 0.0, 0.0) - Sphere.Offset;
			return Particle;
		};
		const double Limit = Boundary.Extent - Sphere.RadiusCm;
		for (int32 Touch = 0; Touch < 40; ++Touch)
		{
			SKKBShipContact::FParticle Inside = AtCentre(0.0);
			Callback->StepParticle_Internal(Inside, 10.0 + Touch, StepS);
			SKKBShipContact::FParticle Outside = AtCentre(Limit + 50.0);
			const SKKBShipContact::FStepResult Result = Callback->StepParticle_Internal(Outside, 10.5 + Touch, StepS);
			if (!TestTrue(TEXT("each outside step is a boundary contact"), Result.bBoundaryContact)) return;
		}
		TArray<SKKBShipContact::FBoundaryContact> Contacts;
		Callback->ConsumeBoundaryContacts(Contacts);
		if (!TestEqual(TEXT("32 boundary contacts are kept"), Contacts.Num(), 32)) return;
		TestEqual(TEXT("the oldest eight were dropped; the oldest kept is stamped with its step start"), Contacts[0].SimTime, 18.5, 1e-9);
		TestEqual(TEXT("the newest is stamped with its step start"), Contacts.Last().SimTime, 49.5, 1e-9);
	});

	It("the pre-tick handler hands the bodies to the callback at the end of the frame", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* Planet = SpawnPlanet(FVector(100000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		FPhysScene_Chaos* Scene = static_cast<FPhysScene_Chaos*>(World->GetPhysicsScene());
		Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback) || !TestNotNull(TEXT("the solver"), Solver)) return;

		constexpr float FrameS = 0.05f;
		// The time at the end of this game frame on the clock the physics side counts: what the solver has already
		// consumed, plus its fixed-step remainder, plus this frame. A bare solver has consumed nothing and has no
		// remainder, so this proves the plumbing (the solver, the frame time, the tokens, the numbers, the CVar), not the
		// clock itself: the other PIE contact spec checks that against the trace's sample age.
		const double ExpectedSampleTime = Solver->GetMarshallingManager().GetExternalTime_External() + Solver->GetAccumulatedTime() + FrameS;
		BroadcastPreTick(FrameS);
		Callback->ApplyProducerInputForTest();
		const SKKBShipContact::FSnapshot& Applied = Callback->GetPhysicsStateForTest().Snapshot;
		TestEqual(TEXT("the sample time is the end of the frame"), Applied.SampleTime, ExpectedSampleTime, 1e-9);
		if (!TestEqual(TEXT("one body"), Applied.Bodies.Num(), 1)) return;
		TestEqual(TEXT("the body's token is the ship's token for it"), Applied.Bodies[0].Token, Ship->GetPlanetContactTokenForTest(Planet));
		TestEqual(TEXT("the body's centre"), Applied.Bodies[0].Centre, Planet->GetCollisionSphere()->GetComponentLocation());

		const PlanetContactMath::FParams Expected = Ship->GetShipNumbers()->GetPlanetContactParams();
		const PlanetContactMath::FParams& Got = Callback->GetPhysicsStateForTest().Params;
		TestEqual(TEXT("bounce comes from the tuning"), Got.Bounce, Expected.Bounce);
		TestEqual(TEXT("slide keep comes from the tuning"), Got.SlideKeep, Expected.SlideKeep);
		TestEqual(TEXT("min bounce speed comes from the tuning"), Got.MinBounceSpeedCmS, Expected.MinBounceSpeedCmS);
		TestEqual(TEXT("max bounce speed comes from the tuning"), Got.MaxBounceSpeedCmS, Expected.MaxBounceSpeedCmS);
		TestEqual(TEXT("cooldown comes from the tuning"), Got.BounceCooldownS, Expected.BounceCooldownS);
		TestTrue(TEXT("the body stage is on by default"), Callback->GetPhysicsStateForTest().bBodyStageEnabled);

		// The dev switch skkb.PlanetContact.Enable turns the body stage off for the next sample.
		ON_SCOPE_EXIT { SetConsoleVariable(TEXT("skkb.PlanetContact.Enable"), 1); };
		SetConsoleVariable(TEXT("skkb.PlanetContact.Enable"), 0);
		BroadcastPreTick(FrameS);
		Callback->ApplyProducerInputForTest();
		TestFalse(TEXT("Enable 0 turns the body stage off"), Callback->GetPhysicsStateForTest().bBodyStageEnabled);
	});

	It("the pre-tick handler samples a sweep velocity over the physics delta and a carry velocity over the game delta", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		APlanet* Planet = SpawnPlanet(FVector(100000, 0, 0));
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;

		// A clamped frame: the game frame took 0.2 s, the engine advanced physics by 1/30 s (the pre-tick gets that one).
		World->Tick(LEVELTICK_TimeOnly, 0.2f);
		if (!TestEqual(TEXT("the world's delta is the game delta"), World->GetDeltaSeconds(), 0.2f)) return;
		BroadcastPreTick(1.0f / 30.0f);
		Planet->SetActorLocation(FVector(100300, 0, 0));
		BroadcastPreTick(1.0f / 30.0f);
		Callback->ApplyProducerInputForTest();
		const SKKBShipContact::FSnapshot& Applied = Callback->GetPhysicsStateForTest().Snapshot;
		if (!TestEqual(TEXT("one body"), Applied.Bodies.Num(), 1)) return;
		TestEqual(TEXT("the sweep velocity is the displacement over the physics delta"), Applied.Bodies[0].VelocityCmS, FVector(9000, 0, 0), 0.1f);
		if (TestTrue(TEXT("the sample has a carry velocity"), Applied.Bodies[0].CarryVelocityCmS.IsSet()))
		{
			TestEqual(TEXT("the carry velocity is the displacement over the game delta"), Applied.Bodies[0].CarryVelocityCmS.GetValue(), FVector(1500, 0, 0), 0.1f);
		}
	});

	It("a disabled body stage skips the bodies and keeps the boundary", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		// The boundary's limit is half a ship radius above the planet's surface: the ship's start, a ship radius plus
		// 5 cm above the surface, is already outside it, and so is the planet's own push-out.
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Extent = 1000.0 + 1.5 * Sphere.RadiusCm;
		Callback->SetBoundary(Boundary);

		Callback->SetBodies(Params, MakeSnapshot(7, 1000.0, 1.0), false);
		Callback->ApplyProducerInputForTest();
		// The ship starts outside the boundary and inside the planet's path.
		SKKBShipContact::FParticle Disabled = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		const SKKBShipContact::FStepResult Off = Callback->StepParticle_Internal(Disabled, 1.0, StepS);
		TestEqual(TEXT("no body contact with the stage off"), Off.Contacts.Num(), 0);
		TestEqual(TEXT("no body resolve with the stage off"), Off.Resolves.Num(), 0);
		TestTrue(TEXT("the boundary still ran"), Off.bBoundaryModified);
		TestTrue(TEXT("and it pulled the ship inside"),
			PlanetContactMath::SphereCentre(Disabled.P, Disabled.Q, Sphere.Offset).Size() <= Boundary.Extent - Sphere.RadiusCm + 1e-6);

		Callback->SetBodies(Params, MakeSnapshot(7, 1000.0, 1.0), true);
		Callback->ApplyProducerInputForTest();
		SKKBShipContact::FParticle Enabled = MakeParticleOnApproach(Sphere, 1000.0, 5.0, 1000.0);
		const SKKBShipContact::FStepResult On = Callback->StepParticle_Internal(Enabled, 1.0 + StepS, StepS);
		TestEqual(TEXT("a body contact with the stage on"), On.Contacts.Num(), 1);
		TestTrue(TEXT("and the boundary ran as well"), On.bBoundaryModified);
	});

	It("the trace keeps the last 512 steps with their sample age", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		const SKKBShipContact::FShipSphere Sphere = Callback->GetShipSphere();
		Callback->SetBodies(Params, MakeSnapshot(7, 1000.0, 2.0), true);
		Callback->ApplyProducerInputForTest();

		ON_SCOPE_EXIT { SetConsoleVariable(TEXT("skkb.PlanetContact.Trace"), 0); };
		SetConsoleVariable(TEXT("skkb.PlanetContact.Trace"), 0);
		SKKBShipContact::FParticle Quiet = MakeParticleOnApproach(Sphere, 1000.0, 500.0, 100.0);
		Callback->StepParticle_Internal(Quiet, 2.0, StepS);
		TestEqual(TEXT("Trace 0 keeps nothing"), Callback->GetTraceForTest().Num(), 0);

		SetConsoleVariable(TEXT("skkb.PlanetContact.Trace"), 1);
		for (int32 Step = 0; Step < 600; ++Step)
		{
			SKKBShipContact::FParticle Particle = MakeParticleOnApproach(Sphere, 1000.0, Step == 599 ? 5.0 : 500.0, Step == 599 ? 1000.0 : 100.0);
			Callback->StepParticle_Internal(Particle, 2.0 + Step * StepS, StepS);
		}
		const TArray<SKKBShipContact::FStepTrace> Trace = Callback->GetTraceForTest();
		if (!TestEqual(TEXT("the last 512 steps are kept"), Trace.Num(), 512)) return;
		TestEqual(TEXT("the oldest kept step is step 88"), Trace[0].StepStart, 2.0 + 88 * StepS, 1e-9);
		TestEqual(TEXT("the newest is step 599"), Trace.Last().StepStart, 2.0 + 599 * StepS, 1e-9);
		TestEqual(TEXT("the sample age is the step start minus the sample time"), Trace[0].SampleAge, 88 * StepS, 1e-9);
		TestEqual(TEXT("the last step's result is kept: it touched the planet"), Trace.Last().Result.Contacts.Num(), 1);
		TestEqual(TEXT("a quiet step has no contact"), Trace[0].Result.Contacts.Num(), 0);
	});

	It("the ride hears a planet contact", [this]()
	{
		if (!ShipCollision || !SphereMesh) return;
		USKKBExpresswayTuning* Tuning = SKKBExpresswayTest::MakeTuning(GetTransientPackage(), TempExpresswayTunings);
		ASKKBExpressway* Expressway = SKKBExpresswayTest::SpawnExpressway(World, FVector::ZeroVector, FVector(200000.0, 0.0, 0.0), Tuning);
		APlanet* Planet = SpawnPlanet(FVector(0, 400000, 0));
		// The ship starts inside the corridor, so its own tick keeps the ride riding.
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision, FVector(100000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestNotNull(TEXT("ship"), Ship)) return;
		USKKBExpresswayRiderComponent* Rider = Ship->ExpresswayRider;
		if (!TestNotNull(TEXT("the rider"), Rider)) return;
		BroadcastPreTick(0.05f);
		const uint32 Token = Ship->GetPlanetContactTokenForTest(Planet);
		if (!TestTrue(TEXT("the planet has a token"), Token != 0)) return;

		Ship->OnContact.AddDynamic(Listener, &USKKBPlanetContactTestListener::HandleContact);
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(36000.0, 0.0, 0.0));
		Rider->StepFromShip();
		if (!TestEqual(TEXT("the ship rides the corridor"), Rider->GetRide(), ESKKBExpresswayRide::Riding)) return;

		Ship->PushPlanetContactsForTest({MakeContact(Token)}, Ship->GetContactGenerationForTest());
		TickShip(Ship);
		TestEqual(TEXT("the ship's own tick leaves the ride riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		TestEqual(TEXT("the contact reached OnContact once"), Listener->ContactCount, 1);

		// The planet contact reached the ride through OnContact after this frame's ride step: the next step takes the hit.
		const FSKKBExpresswaySample Sample = SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(37200.0, 0.0, 0.0));
		const FSKKBExpresswayOutput Hit = Rider->StepRide(Sample);
		TestTrue(TEXT("the next step absorbs the planet's hit"), Hit.bAbsorbedHit);
		TestTrue(TEXT("and starts the hit recovery"), Rider->IsRecoveringFromHit());
		const FSKKBExpresswayOutput Next = Rider->StepRide(Sample);
		TestFalse(TEXT("the hit is taken exactly once"), Next.bAbsorbedHit);

		// The only way a planet contact reaches the ride is OnContact: with the rider off that delegate, the listener
		// still hears the next contact and the ride takes no hit. A direct NotifyHit would fail this.
		Rider->ResetRide();
		Rider->StepFromShip();
		if (!TestEqual(TEXT("the ship rides the corridor again"), Rider->GetRide(), ESKKBExpresswayRide::Riding)) return;
		Ship->OnContact.RemoveAll(Rider);
		Ship->PushPlanetContactsForTest({MakeContact(Token)}, Ship->GetContactGenerationForTest());
		TickShip(Ship);
		TestEqual(TEXT("the listener hears the second contact"), Listener->ContactCount, 2);
		const FSKKBExpresswayOutput Deaf = Rider->StepRide(Sample);
		TestFalse(TEXT("a ride that is not on OnContact takes no hit: the ship never calls NotifyHit for a planet"), Deaf.bAbsorbedHit);
	});

	It("a broken sphere disables planet contact once", [this]()
	{
		if (!SphereMesh) return;
		// A planet gives planet contact something to be disabled for; a body with no mesh has no single sphere.
		SpawnPlanet(FVector(100000, 0, 0));
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, 1);
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		TestTrue(TEXT("the callback has no ship"), Callback->GetShipObject() == nullptr);
		for (int32 Frame = 0; Frame < 3; ++Frame)
		{
			BroadcastPreTick(1.0f / 60.0f);
			TickShip(Ship);
		}
		TestTrue(TEXT("it still has no ship after more frames"), Callback->GetShipObject() == nullptr);
		// The expected error above counts exactly one: a second one would fail this test.
	});

	It("a broken sphere says nothing in a world without planets or stars", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		TickShip(Ship);
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		TestTrue(TEXT("the callback has no ship"), Callback->GetShipObject() == nullptr);
		// No expected error is set: an Error line here would fail the test.
	});

	It("a recovered sphere sets the ship again under a new generation", [this]()
	{
		if (!ShipCollision) return;
		ASKKBShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		FSKKBShipContactCallback* Callback = Ship->GetContactCallbackForTest();
		if (!TestNotNull(TEXT("the ship's contact callback"), Callback)) return;
		TestTrue(TEXT("a body with no mesh has no ship set"), Callback->GetShipObject() == nullptr);

		const uint32 Before = Ship->GetContactGenerationForTest();
		Ship->GetBody()->SetStaticMesh(ShipCollision);
		Ship->ApplyShipTuning();
		TickShip(Ship);
		TestTrue(TEXT("the single-sphere body sets the ship"), Callback->GetShipObject() != nullptr);
		TestTrue(TEXT("under a new generation"), Ship->GetContactGenerationForTest() != Before);
	});

	It("the ship binds the physics pre-tick in BeginPlay and unbinds it in EndPlay", [this]()
	{
		if (!ShipCollision) return;
		FPhysScene_Chaos* Scene = static_cast<FPhysScene_Chaos*>(World->GetPhysicsScene());
		if (!TestNotNull(TEXT("the physics scene"), Scene)) return;
		ASKKBShipPawn* Ship = SpawnShip(ShipCollision);
		if (!TestNotNull(TEXT("ship"), Ship)) return;
		// Bound to this ship, whatever else listens to the scene.
		TestTrue(TEXT("BeginPlay bound the pre-tick"), Scene->OnPhysScenePreTick.IsBoundToObject(Ship));
		World->DestroyActor(Ship);
		TestFalse(TEXT("EndPlay unbound it"), Scene->OnPhysScenePreTick.IsBoundToObject(Ship));
		// A broadcast with no ship is harmless.
		Scene->OnPhysScenePreTick.Broadcast(Scene, 0.05f);
	});

	It("the alignment probe reports the previous sample extrapolated against the new one", [this]()
	{
		SKKBShipContact::FAlignmentLog Log;
		const auto Sample = [](double Time, double X, double VelocityX)
		{
			SKKBShipContact::FSnapshot Snapshot;
			Snapshot.SampleTime = Time;
			Snapshot.Bodies.Add({1, FVector(X, 0, 0), FVector(VelocityX, 0, 0), 100.0});
			return Snapshot;
		};
		TestFalse(TEXT("the first sample has nothing to compare"), Log.Add(Sample(0.0, 0.0, 1000.0)).IsSet());
		// 1/60 s later at 1000 cm/s the extrapolation says x = 16.67; the body is 1.5 cm off that.
		const double Gap = 1.0 / 60.0;
		TestFalse(TEXT("inside the window nothing is reported yet"), Log.Add(Sample(Gap, 1000.0 * Gap + 1.5, 1000.0)).IsSet());
		// A gap over 0.25 s is a discontinuity the tracker resets velocities on: it is not an extrapolation error.
		TestFalse(TEXT("a sample after a long gap is not compared"), Log.Add(Sample(0.5, 9999.0, 0.0)).IsSet());
		TestFalse(TEXT("a body that stayed put has no error"), Log.Add(Sample(0.5 + Gap, 9999.0, 0.0)).IsSet());
		const TOptional<SKKBShipContact::FAlignmentReport> Report = Log.Add(Sample(1.2, 9999.0, 0.0));
		if (!TestTrue(TEXT("a second after the window opened a report is made"), Report.IsSet())) return;
		TestEqual(TEXT("the worst error"), Report->WorstErrorCm, 1.5, 1e-6);
		TestEqual(TEXT("the worst token"), Report->WorstToken, 1u);
		TestEqual(TEXT("the speed of that token"), Report->WorstSpeedCmS, 1000.0, 1e-6);
		TestEqual(TEXT("compared samples"), Report->Samples, 2);
		TestFalse(TEXT("the window restarts"), Log.Add(Sample(1.3, 9999.0, 0.0)).IsSet());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
