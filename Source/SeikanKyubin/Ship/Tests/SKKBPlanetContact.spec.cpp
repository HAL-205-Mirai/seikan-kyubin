#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Ship/SKKBPlanetContact.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "UObject/UObjectGlobals.h"

BEGIN_DEFINE_SPEC(FSKKBPlanetContactSpec, "SKKB.Ship.PlanetContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* Sphere = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
	SKKBPlanetContact::FTracker Tracker;
	SKKBShipContact::FSnapshot Snapshot;

	APlanet* SpawnPlanet(const FVector& Location = FVector::ZeroVector)
	{
		const FTransform Transform(Location);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Transform);
		PlanetVisual->ApplyTo(*Planet);
		FPlanetSpawnParams Params;
		Params.CollisionScale = 1.5f;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(Transform);
		Planet->DispatchBeginPlay();
		return Planet;
	}

	AStar* SpawnStar(const FVector& Location = FVector(10000, 0, 0))
	{
		const FTransform Transform(Location);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Transform);
		Star->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Sphere);
		Star->InitializeFromSystem(FStarSpawnParams());
		Star->FinishSpawning(Transform);
		Star->DispatchBeginPlay();
		return Star;
	}

	// GameDtS < 0: the frame was not clamped, the game delta is the physics delta.
	void Collect(double DtS, double SampleTime, double GameDtS = -1.0)
	{
		SKKBPlanetContact::Collect(*World, DtS, GameDtS < 0.0 ? DtS : GameDtS, SampleTime, Tracker, Snapshot);
	}

	// The single body's sweep and carry velocity in the last Snapshot; (-1, -1, -1) when it is not exactly one body.
	FVector SweepVelocity() const
	{
		return Snapshot.Bodies.Num() == 1 ? Snapshot.Bodies[0].VelocityCmS : FVector(-1);
	}
	FVector CarryVelocity() const
	{
		return Snapshot.Bodies.Num() == 1 ? Snapshot.Bodies[0].CarryVelocityCmS.Get(FVector(-1)) : FVector(-1);
	}

	uint32 TokenOf(AActor* Actor) const
	{
		const uint32* Found = Tracker.Tokens.Find(TObjectKey<AActor>(Actor));
		return Found ? *Found : 0;
	}

	const SKKBShipContact::FBodySample* SampleOf(uint32 Token) const
	{
		return Snapshot.Bodies.FindByPredicate([Token](const SKKBShipContact::FBodySample& Body) { return Body.Token == Token; });
	}

	static PlanetContactMath::FContact MakeContact(uint32 Token, double ApproachSpeedCmS, bool bNewImpact)
	{
		PlanetContactMath::FContact Contact;
		Contact.Token = Token;
		Contact.ApproachSpeedCmS = ApproachSpeedCmS;
		Contact.bNewImpact = bNewImpact;
		return Contact;
	}
END_DEFINE_SPEC(FSKKBPlanetContactSpec)

void FSKKBPlanetContactSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		Tracker = SKKBPlanetContact::FTracker();
		Snapshot = SKKBShipContact::FSnapshot();
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		PlanetVisual.Reset();
		Sphere = nullptr;
	});

	It("Collect uses the scaled sphere", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		// Construction resets the actor scale to 1 (APlanet::ApplyScaleAndCollision), so scale the planet afterwards:
		// only then does the world-scaled radius differ from the sphere's own radius.
		Planet->SetActorScale3D(FVector(2.f));
		AStar* Star = SpawnStar();
		Collect(0.1, 1.0);
		const uint32 PlanetToken = TokenOf(Planet);
		const uint32 StarToken = TokenOf(Star);
		TestTrue(TEXT("the planet has a token"), PlanetToken != 0);
		TestTrue(TEXT("the star has a token"), StarToken != 0);
		TestTrue(TEXT("distinct tokens"), PlanetToken != StarToken);
		TestEqual(TEXT("sample time"), Snapshot.SampleTime, 1.0);
		if (!TestEqual(TEXT("one sample per body"), Snapshot.Bodies.Num(), 2)) return;
		const double PlanetRadius = Planet->GetCollisionSphere()->GetScaledSphereRadius();
		const double PlanetUnscaledRadius = Planet->GetCollisionSphere()->GetUnscaledSphereRadius();
		TestTrue(TEXT("the planet's collision sphere is larger than its body"), PlanetUnscaledRadius > Planet->GetBodyRadiusCm());
		TestEqual(TEXT("the actor scale doubles the sphere"), PlanetRadius, 2.0 * PlanetUnscaledRadius, 0.01);
		const SKKBShipContact::FBodySample* PlanetSample = SampleOf(PlanetToken);
		const SKKBShipContact::FBodySample* StarSample = SampleOf(StarToken);
		if (!TestNotNull(TEXT("planet sample"), PlanetSample) || !TestNotNull(TEXT("star sample"), StarSample)) return;
		TestEqual(TEXT("planet radius"), PlanetSample->RadiusCm, PlanetRadius);
		TestTrue(TEXT("the planet's radius is not the unscaled one"), !FMath::IsNearlyEqual(PlanetSample->RadiusCm, PlanetUnscaledRadius, 1.0));
		TestEqual(TEXT("star radius"), StarSample->RadiusCm, static_cast<double>(Star->GetCollisionSphere()->GetScaledSphereRadius()));
		TestEqual(TEXT("planet centre"), PlanetSample->Centre, Planet->GetCollisionSphere()->GetComponentLocation());
		TestEqual(TEXT("star centre"), StarSample->Centre, Star->GetCollisionSphere()->GetComponentLocation());
		TestEqual(TEXT("planet velocity on the first call"), PlanetSample->VelocityCmS, FVector::ZeroVector);
		TestEqual(TEXT("star velocity on the first call"), StarSample->VelocityCmS, FVector::ZeroVector);

		Planet->SetActorLocation(FVector(300, 0, 0));
		Collect(0.1, 1.1);
		TestEqual(TEXT("tokens are stable"), TokenOf(Planet), PlanetToken);
		PlanetSample = SampleOf(PlanetToken);
		StarSample = SampleOf(StarToken);
		if (!TestNotNull(TEXT("planet sample again"), PlanetSample) || !TestNotNull(TEXT("star sample again"), StarSample)) return;
		TestEqual(TEXT("planet velocity"), PlanetSample->VelocityCmS, FVector(3000, 0, 0), 0.01f);
		TestEqual(TEXT("a body that stayed has no velocity"), StarSample->VelocityCmS, FVector::ZeroVector);
	});

	It("Collect in a world without bodies is empty", [this]()
	{
		Snapshot.Bodies.AddDefaulted();
		Collect(0.1, 1.0);
		TestEqual(TEXT("no bodies"), Snapshot.Bodies.Num(), 0);
		TestEqual(TEXT("sample time"), Snapshot.SampleTime, 1.0);
		TestEqual(TEXT("no tokens"), Tracker.Tokens.Num(), 0);
	});

	It("Collect skips a body whose sphere has no radius", [this]()
	{
		if (!Sphere) return;
		APlanet* Flicker = SpawnPlanet();
		APlanet* Full = SpawnPlanet(FVector(5000, 0, 0));
		Collect(0.1, 1.0);
		const uint32 FirstToken = TokenOf(Flicker);
		TestTrue(TEXT("it has a token while it has a radius"), FirstToken != 0);
		TestEqual(TEXT("two samples"), Snapshot.Bodies.Num(), 2);

		USphereComponent* Collision = Flicker->GetCollisionSphere();
		const float Radius = Collision->GetUnscaledSphereRadius();
		Collision->SetSphereRadius(0.f);
		Collect(0.1, 1.1);
		if (!TestEqual(TEXT("one sample without its radius"), Snapshot.Bodies.Num(), 1)) return;
		TestEqual(TEXT("the sample is the planet with a radius"), Snapshot.Bodies[0].Token, TokenOf(Full));
		TestEqual(TEXT("the skipped one counts as absent"), TokenOf(Flicker), 0u);

		Collision->SetSphereRadius(Radius);
		Collect(0.1, 1.2);
		TestEqual(TEXT("two samples again"), Snapshot.Bodies.Num(), 2);
		TestTrue(TEXT("it returns"), TokenOf(Flicker) != 0);
		TestTrue(TEXT("it gets a new token when it returns"), TokenOf(Flicker) != FirstToken);
	});

	It("Collect gives no velocity for a non-positive step", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		Collect(0.1, 1.0);
		Planet->SetActorLocation(FVector(300, 0, 0));
		Collect(0.0, 1.1);
		if (TestEqual(TEXT("body"), Snapshot.Bodies.Num(), 1))
		{
			TestEqual(TEXT("zero step"), Snapshot.Bodies[0].VelocityCmS, FVector::ZeroVector);
		}
		Planet->SetActorLocation(FVector(600, 0, 0));
		Collect(-0.1, 1.2);
		if (TestEqual(TEXT("body"), Snapshot.Bodies.Num(), 1))
		{
			TestEqual(TEXT("negative step"), Snapshot.Bodies[0].VelocityCmS, FVector::ZeroVector);
		}
	});

	It("Collect gives the sweep velocity over the physics delta and the carry velocity over the game delta", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		AStar* Star = SpawnStar();
		Collect(1.0 / 30.0, 1.0);
		const uint32 StarToken = TokenOf(Star);

		// A clamped frame: the game frame took 0.2 s, physics advanced 1/30 s. The planet moved 300 cm.
		Planet->SetActorLocation(FVector(300, 0, 0));
		Collect(1.0 / 30.0, 1.0 + 1.0 / 30.0, 0.2);
		if (!TestEqual(TEXT("two samples"), Snapshot.Bodies.Num(), 2)) return;
		const SKKBShipContact::FBodySample* PlanetSample = SampleOf(TokenOf(Planet));
		const SKKBShipContact::FBodySample* StarSample = SampleOf(StarToken);
		if (!TestNotNull(TEXT("planet sample"), PlanetSample) || !TestNotNull(TEXT("star sample"), StarSample)) return;
		TestEqual(TEXT("the sweep velocity is the displacement over the physics delta"), PlanetSample->VelocityCmS, FVector(9000, 0, 0), 0.01f);
		if (TestTrue(TEXT("the sample has a carry velocity"), PlanetSample->CarryVelocityCmS.IsSet()))
		{
			TestEqual(TEXT("the carry velocity is the displacement over the game delta"), PlanetSample->CarryVelocityCmS.GetValue(), FVector(1500, 0, 0), 0.01f);
		}
		TestEqual(TEXT("a body that stayed has neither velocity"), StarSample->VelocityCmS, FVector::ZeroVector);
		TestEqual(TEXT("a body that stayed has no carry velocity"), StarSample->CarryVelocityCmS.Get(FVector(-1)), FVector::ZeroVector);

		// A frame that was not clamped: the same delta twice, and the two velocities are the same.
		Planet->SetActorLocation(FVector(600, 0, 0));
		Collect(0.1, 1.5, 0.1);
		const SKKBShipContact::FBodySample* Again = SampleOf(TokenOf(Planet));
		if (!TestNotNull(TEXT("planet sample again"), Again)) return;
		TestEqual(TEXT("unclamped sweep velocity"), Again->VelocityCmS, FVector(3000, 0, 0), 0.01f);
		TestEqual(TEXT("unclamped carry velocity is the same"), Again->CarryVelocityCmS.Get(FVector(-1)), FVector(3000, 0, 0), 0.01f);
	});

	It("Collect without a game delta gives the carry velocity the sweep velocity", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		Collect(0.1, 1.0);
		Planet->SetActorLocation(FVector(300, 0, 0));
		// A frame with no game delta (a paused world, or a bare world that never ticked): nothing to divide by.
		Collect(0.1, 1.1, 0.0);
		TestEqual(TEXT("sweep velocity"), SweepVelocity(), FVector(3000, 0, 0), 0.01f);
		TestEqual(TEXT("carry velocity is the sweep velocity"), CarryVelocity(), FVector(3000, 0, 0), 0.01f);
	});

	It("Collect resets the velocity history only on a backwards clock, not on a hitch", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		Collect(0.1, 1.0);
		const auto Move = [&](double X, double DtS, double SampleTime, double GameDtS)
		{
			Planet->SetActorLocation(FVector(X, 0, 0));
			Collect(DtS, SampleTime, GameDtS);
		};
		// A hitch: the game frame took 0.3 s and the engine advanced physics by 1/30 s. The planet jumped 300 cm in that
		// frame and the sweep has to cover the jump, so both velocities stay: the sweep is 9000 cm/s (the step's motion),
		// the carry 1000 cm/s (the planet's real speed, the mean over the frame).
		Move(300, 1.0 / 30.0, 1.0 + 1.0 / 30.0, 0.3);
		TestEqual(TEXT("a hitch keeps the sweep velocity"), SweepVelocity(), FVector(9000, 0, 0), 0.01f);
		TestEqual(TEXT("a hitch keeps the carry velocity"), CarryVelocity(), FVector(1000, 0, 0), 0.01f);
		// Even a 0.4 s frame, the longest the engine allows.
		Move(600, 1.0 / 30.0, 1.0 + 2.0 / 30.0, 0.4);
		TestEqual(TEXT("a 0.4 s frame keeps the sweep velocity"), SweepVelocity(), FVector(9000, 0, 0), 0.01f);
		TestEqual(TEXT("a 0.4 s frame keeps the carry velocity"), CarryVelocity(), FVector(750, 0, 0), 0.01f);
		// The clock going backwards: dropped steps. Nothing before it says anything about speed.
		Move(900, 0.1, 1.0, 0.1);
		TestEqual(TEXT("a backwards clock: no sweep velocity"), SweepVelocity(), FVector::ZeroVector);
		TestEqual(TEXT("a backwards clock: no carry velocity"), CarryVelocity(), FVector::ZeroVector);
		Move(1200, 0.1, 1.1, 0.1);
		TestEqual(TEXT("the history restarts from the backwards clock: sweep velocity"), SweepVelocity(), FVector(3000, 0, 0), 0.01f);
		TestEqual(TEXT("the history restarts from the backwards clock: carry velocity"), CarryVelocity(), FVector(3000, 0, 0), 0.01f);
		// A long gap on the physics clock alone changes nothing: the frame was short.
		Move(1500, 0.1, 2.1, 0.1);
		TestEqual(TEXT("a sample-time gap alone: sweep velocity"), SweepVelocity(), FVector(3000, 0, 0), 0.01f);
		TestEqual(TEXT("a sample-time gap alone: carry velocity"), CarryVelocity(), FVector(3000, 0, 0), 0.01f);
	});

	It("tokens are never reused across a respawn", [this]()
	{
		if (!Sphere) return;
		APlanet* Old = SpawnPlanet();
		Collect(0.1, 1.0);
		const uint32 OldToken = TokenOf(Old);
		TestTrue(TEXT("the old planet has a token"), OldToken != 0);
		const TObjectKey<AActor> OldKey(Old);
		const uint32 OldUniqueId = Old->GetUniqueID();
		Old->Destroy();
		// Only after garbage collection can the new actor take the old one's object slot, which is what a key built
		// from the pointer or the unique id would confuse; the serial number in the key must tell them apart.
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
		APlanet* Respawned = SpawnPlanet();
		if (Respawned->GetUniqueID() == OldUniqueId)
		{
			TestTrue(TEXT("the reused slot gives a different actor key"), !(TObjectKey<AActor>(Respawned) == OldKey));
		}
		else
		{
			AddInfo(TEXT("The respawned planet did not get the old planet's object slot, so the reused-slot case was not exercised."));
		}
		Collect(0.1, 1.1);
		const uint32 NewToken = TokenOf(Respawned);
		TestTrue(TEXT("the new planet has a token"), NewToken != 0);
		TestTrue(TEXT("the new token differs"), NewToken != OldToken);
		TestTrue(TEXT("the new token is higher"), NewToken > OldToken);
		TestFalse(TEXT("the old owner is pruned"), Tracker.Owners.Contains(OldToken));
		TestFalse(TEXT("the old centre is pruned"), Tracker.PreviousCentres.Contains(OldToken));
		TestEqual(TEXT("one actor key is left"), Tracker.Tokens.Num(), 1);
		TestEqual(TEXT("one sample"), Snapshot.Bodies.Num(), 1);
		TestEqual(TEXT("the respawn starts with no velocity"), Snapshot.Bodies.Num() == 1 ? Snapshot.Bodies[0].VelocityCmS : FVector(-1), FVector::ZeroVector);

		const TArray<PlanetContactMath::FContact> Contacts = {MakeContact(OldToken, 400, true)};
		TestEqual(TEXT("a contact with the old token gives no event"), SKKBPlanetContact::MakeEvents(Contacts, Tracker, 2.0).Num(), 0);
	});

	It("a reused object slot does not bring a token back", [this]()
	{
		if (!Sphere) return;
		// One respawn may not land in the freed slot, so respawn with a collection in between until one does.
		TSet<uint32> UsedTokens;
		TSet<uint32> UsedUniqueIds;
		TArray<TObjectKey<AActor>> UsedKeys;
		bool bSlotReused = false;
		for (int32 Generation = 0; Generation < 12; ++Generation)
		{
			APlanet* Planet = SpawnPlanet();
			Collect(0.1, 1.0 + 0.1 * Generation);
			const uint32 Token = TokenOf(Planet);
			TestTrue(TEXT("a token is never handed out twice"), Token != 0 && !UsedTokens.Contains(Token));
			UsedTokens.Add(Token);
			const TObjectKey<AActor> Key(Planet);
			if (UsedUniqueIds.Contains(Planet->GetUniqueID()))
			{
				bSlotReused = true;
				TestFalse(TEXT("an actor in a reused slot gets a key of its own"), UsedKeys.Contains(Key));
			}
			UsedKeys.Add(Key);
			UsedUniqueIds.Add(Planet->GetUniqueID());
			Planet->Destroy();
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
		}
		if (!bSlotReused)
		{
			AddInfo(TEXT("No respawned planet got a freed object slot, so the reused-slot case was not exercised."));
		}
	});

	It("MakeEvents prefers the new impact", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		AStar* Star = SpawnStar();
		Collect(0.1, 1.0);
		const uint32 PlanetToken = TokenOf(Planet);
		const uint32 StarToken = TokenOf(Star);
		if (!TestTrue(TEXT("two tokens"), PlanetToken != 0 && StarToken != 0 && PlanetToken != StarToken)) return;

		PlanetContactMath::FContact NewHit = MakeContact(PlanetToken, 400, true);
		NewHit.Point = FVector(1, 2, 3);
		NewHit.Normal = FVector::UpVector;
		NewHit.NormalDeltaVelocityCmS = FVector(0, 0, 20);
		PlanetContactMath::FContact Continuing = MakeContact(PlanetToken, 900, false);
		Continuing.Point = FVector(4, 5, 6);
		Continuing.Normal = FVector::ForwardVector;
		Continuing.NormalDeltaVelocityCmS = FVector(50, 0, 0);
		PlanetContactMath::FContact StarHit = MakeContact(StarToken, 250, false);
		StarHit.Point = FVector(7, 8, 9);
		StarHit.Normal = FVector::RightVector;
		StarHit.NormalDeltaVelocityCmS = FVector(0, 10, 0);

		const double MassKg = 3.0;
		const TArray<PlanetContactMath::FContact> Contacts = {StarHit, Continuing, NewHit};
		const TArray<FFlightContactEvent> Events = SKKBPlanetContact::MakeEvents(Contacts, Tracker, MassKg);
		if (!TestEqual(TEXT("two events"), Events.Num(), 2)) return;
		const bool bPlanetFirst = PlanetToken < StarToken;
		TestTrue(TEXT("events come out in ascending token order"), (Events[0].OtherActor == Planet) == bPlanetFirst);
		const FFlightContactEvent& PlanetEvent = Events[bPlanetFirst ? 0 : 1];
		const FFlightContactEvent& StarEvent = Events[bPlanetFirst ? 1 : 0];

		TestTrue(TEXT("the planet's event is a new impact"), PlanetEvent.bNewImpact);
		TestEqual(TEXT("the planet's speed is the new impact's"), PlanetEvent.ImpactSpeedMs, 4.f);
		TestEqual(TEXT("the planet's point"), PlanetEvent.ImpactPoint, NewHit.Point);
		TestEqual(TEXT("the planet's normal"), PlanetEvent.ImpactNormal, NewHit.Normal);
		TestEqual(TEXT("the planet's impulse"), PlanetEvent.NormalImpulse, MassKg * NewHit.NormalDeltaVelocityCmS);
		TestTrue(TEXT("the planet's actor"), PlanetEvent.OtherActor == Planet);
		TestTrue(TEXT("the planet's component is its collision sphere"), PlanetEvent.OtherComponent == Planet->GetCollisionSphere());

		TestFalse(TEXT("the star's event continues"), StarEvent.bNewImpact);
		TestEqual(TEXT("the star's speed"), StarEvent.ImpactSpeedMs, 2.5f);
		TestEqual(TEXT("the star's point"), StarEvent.ImpactPoint, StarHit.Point);
		TestEqual(TEXT("the star's normal"), StarEvent.ImpactNormal, StarHit.Normal);
		TestEqual(TEXT("the star's impulse"), StarEvent.NormalImpulse, MassKg * StarHit.NormalDeltaVelocityCmS);
		TestTrue(TEXT("the star's actor"), StarEvent.OtherActor == Star);
		TestTrue(TEXT("the star's component is its collision sphere"), StarEvent.OtherComponent == Star->GetCollisionSphere());
	});

	It("MakeEvents picks the fastest of the same kind", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = SpawnPlanet();
		Collect(0.1, 1.0);
		const uint32 Token = TokenOf(Planet);
		PlanetContactMath::FContact Slow = MakeContact(Token, 300, false);
		Slow.Point = FVector(1, 0, 0);
		PlanetContactMath::FContact Fast = MakeContact(Token, 700, false);
		Fast.Point = FVector(2, 0, 0);
		const TArray<PlanetContactMath::FContact> Contacts = {Slow, Fast};
		const TArray<FFlightContactEvent> Events = SKKBPlanetContact::MakeEvents(Contacts, Tracker, 1.0);
		if (!TestEqual(TEXT("one event"), Events.Num(), 1)) return;
		TestEqual(TEXT("the faster speed"), Events[0].ImpactSpeedMs, 7.f);
		TestEqual(TEXT("the faster point"), Events[0].ImpactPoint, Fast.Point);
		TestFalse(TEXT("still a continuing touch"), Events[0].bNewImpact);

		const TArray<PlanetContactMath::FContact> NewImpacts = {MakeContact(Token, 700, true), MakeContact(Token, 300, true)};
		const TArray<FFlightContactEvent> NewEvents = SKKBPlanetContact::MakeEvents(NewImpacts, Tracker, 1.0);
		if (!TestEqual(TEXT("one event for new impacts"), NewEvents.Num(), 1)) return;
		TestEqual(TEXT("the faster new impact"), NewEvents[0].ImpactSpeedMs, 7.f);
		TestTrue(TEXT("a new impact"), NewEvents[0].bNewImpact);
	});

	It("MakeEvents skips an owner that is gone", [this]()
	{
		if (!Sphere) return;
		APlanet* Gone = SpawnPlanet();
		AStar* Alive = SpawnStar();
		Collect(0.1, 1.0);
		const uint32 GoneToken = TokenOf(Gone);
		const uint32 AliveToken = TokenOf(Alive);
		Gone->Destroy();
		const TArray<PlanetContactMath::FContact> Contacts = {MakeContact(GoneToken, 400, true), MakeContact(AliveToken, 500, true)};
		const TArray<FFlightContactEvent> Events = SKKBPlanetContact::MakeEvents(Contacts, Tracker, 1.0);
		if (!TestEqual(TEXT("only the live body gets an event"), Events.Num(), 1)) return;
		TestTrue(TEXT("the event is the live body's"), Events[0].OtherActor == Alive);
		TestEqual(TEXT("its speed"), Events[0].ImpactSpeedMs, 5.f);
	});
}

#endif
