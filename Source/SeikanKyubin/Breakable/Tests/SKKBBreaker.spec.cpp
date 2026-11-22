#include "Misc/AutomationTest.h"

#include "Breakable/SKKBBreakableComponent.h"
#include "Breakable/SKKBBreakerComponent.h"
#include "Breakable/SKKBBreaking.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBBreakerSpec, "SKKB.Breakable.Breaker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AActor* BreakerActor = nullptr;
	USKKBBreakerComponent* Breaker = nullptr;

	/** A bare actor at LocationCm: the plain breaker's owner, or the rock that carries several colliders. */
	AActor* SpawnActorAt(const FVector& LocationCm)
	{
		return World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(LocationCm)) : nullptr;
	}

	/** One more sphere on Actor at OffsetCm, registered so its query shape and bounds are real. */
	USphereComponent* AddSphere(AActor* Actor, FName Name, const FVector& OffsetCm, float RadiusCm)
	{
		if (!Actor || !Actor->GetRootComponent())
		{
			return nullptr;
		}
		USphereComponent* Sphere = NewObject<USphereComponent>(Actor, Name);
		Sphere->InitSphereRadius(RadiusCm);
		Sphere->SetupAttachment(Actor->GetRootComponent());
		Sphere->SetRelativeLocation(OffsetCm);
		Sphere->RegisterComponent();
		return Sphere;
	}

	/** A breakable on Actor whose collider is the sphere NamedCollider; unset falls back to the largest primitive. */
	USKKBBreakableComponent* AddBreakable(AActor* Actor, FName Name, const TCHAR* NamedCollider = nullptr)
	{
		if (!Actor)
		{
			return nullptr;
		}
		USKKBBreakableComponent* Breakable = NewObject<USKKBBreakableComponent>(Actor, Name);
		if (NamedCollider)
		{
			Breakable->Collider.PathToComponent = NamedCollider;
		}
		Breakable->RegisterComponent();
		return Breakable;
	}

	/** An actor with one sphere root of RadiusCm and the breakable on it; begun play so its collider is configured. */
	USKKBBreakableComponent* SpawnRock(const FVector& LocationCm, float RadiusCm)
	{
		AActor* Rock = SpawnActorAt(FVector::ZeroVector);
		if (!Rock)
		{
			return nullptr;
		}
		USphereComponent* Sphere = NewObject<USphereComponent>(Rock, TEXT("RockSphere"));
		Sphere->InitSphereRadius(RadiusCm);
		Rock->SetRootComponent(Sphere);
		Sphere->RegisterComponent();
		// The actor spawned with no root, so its spawn transform had nowhere to go; place the new root now.
		Rock->SetActorLocation(LocationCm);
		USKKBBreakableComponent* RockBreakable = AddBreakable(Rock, TEXT("Breakable"));
		Rock->DispatchBeginPlay();
		return RockBreakable;
	}

	/** The engine sweep from the plain breaker actor, at rest. */
	int32 BreakAlong(const FVector& FromCm, const FVector& ToCm, double RadiusCm,
		TArray<USKKBBreakableComponent*>* OutBroken = nullptr)
	{
		return World && BreakerActor
			? SKKBBreaking::BreakAlong(*World, FromCm, ToCm, RadiusCm, *BreakerActor, FVector::ZeroVector, OutBroken)
			: 0;
	}

	/** The game ship, begun play; null without a world. */
	ASKKBShipPawn* SpawnShip()
	{
		ASKKBShipPawn* Ship = SKKBScoreTest::SpawnShip(World);
		if (Ship)
		{
			Ship->DispatchBeginPlay();
		}
		return Ship;
	}

	/**
	 * Sets the ship's body flying at VelocityCmS; true when its body then has that velocity. A velocity needs a
	 * physics body, so the body gets the engine's cube (the speed effects spec's own helper does the same).
	 */
	bool FlyShip(ASKKBShipPawn* Ship, const FVector& VelocityCmS)
	{
		UStaticMeshComponent* Body = Ship ? Ship->GetBody() : nullptr;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Body || !Cube)
		{
			return false;
		}
		Body->SetStaticMesh(Cube);
		Body->SetPhysicsLinearVelocity(VelocityCmS);
		return Body->GetPhysicsLinearVelocity().Equals(VelocityCmS, 1.0);
	}

	/** One breaker frame, as the owner's tick would run it. */
	void TickBreaker(USKKBBreakerComponent* BreakerToTick, float DeltaSeconds)
	{
		if (BreakerToTick)
		{
			BreakerToTick->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
		}
	}

END_DEFINE_SPEC(FSKKBBreakerSpec)

void FSKKBBreakerSpec::Define()
{
	BeforeEach([this]()
	{
		World = SKKBScoreTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		SKKBScoreTest::InitializeActorsForPlay(World);
		BreakerActor = SpawnActorAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("breaker owner"), BreakerActor))
		{
			return;
		}
		Breaker = NewObject<USKKBBreakerComponent>(BreakerActor, TEXT("Breaker"));
		Breaker->RegisterComponent();
		// A behaviour test sets its own sweep radius (seikan-sdd 7): the class default is not what these cases mean.
		Breaker->RadiusCm = 100.f;
		TestNotNull(TEXT("breaker component"), Breaker);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		BreakerActor = nullptr;
		Breaker = nullptr;
	});

	It("tells a jump from a frame of flight", [this]()
	{
		TestTrue(TEXT("1000 cm in a frame at 60 m/s is a jump"),
			SKKBBreaking::IsJump(FVector::ZeroVector, FVector(1000.0, 0.0, 0.0), 6000.0, 1.0 / 60.0));
		TestFalse(TEXT("150 cm in a frame at 60 m/s is flight"),
			SKKBBreaking::IsJump(FVector::ZeroVector, FVector(150.0, 0.0, 0.0), 6000.0, 1.0 / 60.0));
		TestFalse(TEXT("90 cm at rest is flight"),
			SKKBBreaking::IsJump(FVector::ZeroVector, FVector(90.0, 0.0, 0.0), 0.0, 1.0 / 60.0));
		TestFalse(TEXT("100 cm at rest is the floor itself, not a jump"),
			SKKBBreaking::IsJump(FVector::ZeroVector, FVector(100.0, 0.0, 0.0), 0.0, 1.0 / 60.0));
	});

	It("breaks every rock the segment crosses, nearest first", [this]()
	{
		// Spawned out of order: the break order must come from the sweep, not from the world's component order.
		USKKBBreakableComponent* Far = SpawnRock(FVector(500.0, 0.0, 0.0), 50.f);
		USKKBBreakableComponent* Near = SpawnRock(FVector(100.0, 0.0, 0.0), 50.f);
		USKKBBreakableComponent* Middle = SpawnRock(FVector(300.0, 0.0, 0.0), 50.f);
		TArray<USKKBBreakableComponent*> Broken;

		const int32 BrokenCount = BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 100.0, &Broken);
		TestEqual(TEXT("three rocks broke"), BrokenCount, 3);
		if (!TestEqual(TEXT("three breakables came back"), Broken.Num(), 3))
		{
			return;
		}
		TestTrue(TEXT("the rock at 100 cm broke first"), Broken[0] == Near);
		TestTrue(TEXT("the rock at 300 cm broke second"), Broken[1] == Middle);
		TestTrue(TEXT("the rock at 500 cm broke last"), Broken[2] == Far);
		TestTrue(TEXT("the near rock is broken"), Near && Near->IsBroken());
		TestTrue(TEXT("the middle rock is broken"), Middle && Middle->IsBroken());
		TestTrue(TEXT("the far rock is broken"), Far && Far->IsBroken());
	});

	It("misses a rock beside the path", [this]()
	{
		USKKBBreakableComponent* Outside = SpawnRock(FVector(300.0, 260.0, 0.0), 50.f);
		TestEqual(TEXT("the rock outside the swept sphere"), BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 100.0), 0);
		USKKBBreakableComponent* Inside = SpawnRock(FVector(300.0, 140.0, 0.0), 50.f);
		TestEqual(TEXT("the rock inside it"), BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 100.0), 1);
		TestFalse(TEXT("the outside rock is intact"), Outside && Outside->IsBroken());
		TestTrue(TEXT("the inside rock broke"), Inside && Inside->IsBroken());
	});

	It("breaks a rock it starts inside", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(300.0, 0.0, 0.0), 50.f);
		TestEqual(TEXT("the rock under the start"), BreakAlong(FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 0.0), 100.0), 1);
		TestTrue(TEXT("the rock broke"), Rock && Rock->IsBroken());
	});

	It("breaks the breakable whose collider was hit", [this]()
	{
		AActor* Rock = SpawnActorAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("the rock"), Rock))
		{
			return;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Rock, TEXT("RockRoot"));
		Rock->SetRootComponent(Root);
		Root->RegisterComponent();
		AddSphere(Rock, TEXT("FirstSphere"), FVector(0.0, 0.0, 0.0), 50.f);
		AddSphere(Rock, TEXT("SecondSphere"), FVector(400.0, 0.0, 0.0), 50.f);
		USKKBBreakableComponent* First = AddBreakable(Rock, TEXT("FirstBreakable"), TEXT("FirstSphere"));
		USKKBBreakableComponent* Second = AddBreakable(Rock, TEXT("SecondBreakable"), TEXT("SecondSphere"));
		Rock->DispatchBeginPlay();

		TestEqual(TEXT("only the touched breakable broke"),
			BreakAlong(FVector(400.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 10.0), 1);
		TestFalse(TEXT("the untouched breakable stays whole"), First && First->IsBroken());
		TestTrue(TEXT("the touched breakable broke"), Second && Second->IsBroken());
	});

	It("is not stopped by a blocking body", [this]()
	{
		SpawnRock(FVector(100.0, 0.0, 0.0), 50.f);
		SpawnRock(FVector(300.0, 0.0, 0.0), 50.f);
		SpawnRock(FVector(500.0, 0.0, 0.0), 50.f);

		AActor* Blocker = SpawnActorAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("the blocking body"), Blocker))
		{
			return;
		}
		USphereComponent* BlockerSphere = NewObject<USphereComponent>(Blocker, TEXT("BlockerSphere"));
		BlockerSphere->InitSphereRadius(50.f);
		Blocker->SetRootComponent(BlockerSphere);
		BlockerSphere->RegisterComponent();
		Blocker->SetActorLocation(FVector(200.0, 0.0, 0.0));
		BlockerSphere->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);

		TestEqual(TEXT("all three rocks break through the blocker"),
			BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(600.0, 0.0, 0.0), 100.0), 3);
		TestFalse(TEXT("the blocker is not hidden"), Blocker->IsHidden());
		TestTrue(TEXT("the blocker is not scaled"), Blocker->GetActorScale3D().Equals(FVector::OneVector));
		TestTrue(TEXT("the blocker still collides"),
			BlockerSphere->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
	});

	It("finds nothing on a broken rock", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(300.0, 0.0, 0.0), 50.f);
		TestEqual(TEXT("the first sweep breaks it"),
			BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 100.0), 1);
		TestTrue(TEXT("it is broken"), Rock && Rock->IsBroken());
		TestEqual(TEXT("the second sweep finds nothing"),
			BreakAlong(FVector(-100.0, 0.0, 0.0), FVector(500.0, 0.0, 0.0), 100.0), 0);
	});

	It("does not sweep a jump", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(5000.0, 0.0, 0.0), 50.f);
		if (!Breaker)
		{
			return;
		}
		TestEqual(TEXT("the first call only records"),
			Breaker->SweepTo(FVector::ZeroVector, FVector::ZeroVector, 1.0f / 60.0f), 0);
		TestEqual(TEXT("the jump sweeps nothing"),
			Breaker->SweepTo(FVector(10000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0), 1.0f / 60.0f), 0);
		TestFalse(TEXT("the rock on the jumped segment is intact"), Rock && Rock->IsBroken());
	});

	It("skips the sweep across a relocation", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(420.0, 0.0, 0.0), 20.f);
		if (!Breaker)
		{
			return;
		}
		TestEqual(TEXT("the first call only records"),
			Breaker->SweepTo(FVector(400.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f), 0);
		Breaker->ForgetPosition();
		// 50 cm of flight: under the 100 cm jump floor, so only ForgetPosition can keep the rock whole here.
		TestEqual(TEXT("the call after the relocation only records"),
			Breaker->SweepTo(FVector(450.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f), 0);
		TestFalse(TEXT("the rock across the skipped segment is intact"), Rock && Rock->IsBroken());
		TestEqual(TEXT("the next call sweeps from where the relocation landed"),
			Breaker->SweepTo(FVector(550.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f), 1);
		TestTrue(TEXT("the rock broke"), Rock && Rock->IsBroken());
	});

	It("gives the ship a breaker of its collision radius", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("the ship"), Ship))
		{
			return;
		}
		USKKBBreakerComponent* ShipBreaker = Ship->GetBreaker();
		if (!TestNotNull(TEXT("the ship has its breaker"), ShipBreaker))
		{
			return;
		}
		const USKKBShipTuning* Numbers = Ship->GetShipNumbers();
		if (!TestNotNull(TEXT("the ship numbers"), Numbers))
		{
			return;
		}
		TestEqual(TEXT("the breaker's radius is the collision radius in cm"),
			ShipBreaker->RadiusCm, Numbers->CollisionRadiusM * 100.f, 1e-4f);
	});

	It("skips the sweep across a ResetTo", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		USKKBBreakerComponent* ShipBreaker = Ship ? Ship->GetBreaker() : nullptr;
		if (!TestNotNull(TEXT("the ship's breaker"), ShipBreaker))
		{
			return;
		}
		TestEqual(TEXT("the first call only records"),
			ShipBreaker->SweepTo(FVector::ZeroVector, FVector::ZeroVector, 1.0f / 60.0f), 0);
		USKKBBreakableComponent* Rock = SpawnRock(FVector(45.0, 0.0, 0.0), 5.f);
		// 90 cm is under the 100 cm jump floor at rest: only OnFlightRelocated's ForgetPosition can stop the sweep.
		Ship->ResetTo(FTransform(FVector(90.0, 0.0, 0.0)));
		TestEqual(TEXT("the call after the reset only records"),
			ShipBreaker->SweepTo(FVector(90.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f), 0);
		TestFalse(TEXT("the rock across the reset segment is intact"), Rock && Rock->IsBroken());
		TestTrue(TEXT("the next call sweeps again"),
			ShipBreaker->SweepTo(FVector(180.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f) >= 1);
		TestTrue(TEXT("the rock broke"), Rock && Rock->IsBroken());
	});

	It("skips the sweep across a TeleportTo", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		USKKBBreakerComponent* ShipBreaker = Ship ? Ship->GetBreaker() : nullptr;
		if (!TestNotNull(TEXT("the ship's breaker"), ShipBreaker))
		{
			return;
		}
		TestEqual(TEXT("the first call only records"),
			ShipBreaker->SweepTo(FVector::ZeroVector, FVector::ZeroVector, 1.0f / 60.0f), 0);
		USKKBBreakableComponent* Rock = SpawnRock(FVector(45.0, 0.0, 0.0), 5.f);
		Ship->TeleportTo(FTransform(FVector(90.0, 0.0, 0.0)));
		TestEqual(TEXT("the call after the teleport only records"),
			ShipBreaker->SweepTo(FVector(90.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f), 0);
		TestFalse(TEXT("the rock across the teleported segment is intact"), Rock && Rock->IsBroken());
		TestTrue(TEXT("the next call sweeps again"),
			ShipBreaker->SweepTo(FVector(180.0, 0.0, 0.0), FVector::ZeroVector, 1.0f / 60.0f) >= 1);
		TestTrue(TEXT("the rock broke"), Rock && Rock->IsBroken());
	});

	It("sweeps from the ship's own tick at its flight velocity", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		USKKBBreakerComponent* ShipBreaker = Ship ? Ship->GetBreaker() : nullptr;
		if (!TestNotNull(TEXT("the ship's breaker"), ShipBreaker))
		{
			return;
		}
		if (!TestTrue(TEXT("the body holds 60 m/s"), FlyShip(Ship, FVector(6000.0, 0.0, 0.0))))
		{
			return;
		}
		TickBreaker(ShipBreaker, 1.0f / 60.0f); // records the spawn position

		USKKBBreakableComponent* First = SpawnRock(FVector(75.0, 0.0, 0.0), 5.f);
		Ship->AddActorWorldOffset(FVector(150.0, 0.0, 0.0));
		TickBreaker(ShipBreaker, 1.0f / 60.0f);
		TestTrue(TEXT("the rock within a frame at 60 m/s breaks"), First && First->IsBroken());

		USKKBBreakableComponent* Second = SpawnRock(FVector(650.0, 0.0, 0.0), 5.f);
		// 1000 cm in a frame is a jump at 60 m/s; a velocity read as 100 times too large would sweep it.
		Ship->AddActorWorldOffset(FVector(1000.0, 0.0, 0.0));
		TickBreaker(ShipBreaker, 1.0f / 60.0f);
		TestFalse(TEXT("a relocation-sized step breaks nothing"), Second && Second->IsBroken());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
