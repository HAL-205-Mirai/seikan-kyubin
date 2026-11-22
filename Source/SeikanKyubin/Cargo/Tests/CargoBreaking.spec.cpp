#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "AsteroidBelt/SKKBAsteroid.h"
#include "AsteroidBelt/SKKBAsteroidBelt.h"
#include "Breakable/SKKBBreakableComponent.h"
#include "Cargo/CargoActor.h"
#include "Components/SphereComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoBreakingSpec, "SKKB.Cargo.Breaking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	bool bHasWorldContext = false;
	ASKKBShipPawn* Ship = nullptr;

	/** A rock at LocationCm: one sphere root with the breakable on it, begun play so its collider answers queries. */
	USKKBBreakableComponent* SpawnRock(const FVector& LocationCm, float RadiusCm)
	{
		AActor* Rock = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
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
		USKKBBreakableComponent* Breakable = NewObject<USKKBBreakableComponent>(Rock, TEXT("Breakable"));
		Breakable->RegisterComponent();
		Rock->DispatchBeginPlay();
		return Breakable;
	}

	/** A cargo held at LocationCm, launched along +X with the test ship as its instigator. */
	ACargoActor* LaunchCargoAt(const FVector& LocationCm)
	{
		if (!World)
		{
			return nullptr;
		}
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(LocationCm, FRotator::ZeroRotator);
		if (!Cargo)
		{
			return nullptr;
		}
		Cargo->SetInstigator(Ship);
		TestTrue(TEXT("launched"), Cargo->Launch(LocationCm + FVector(5000.0, 0.0, 0.0), FVector::ZeroVector));
		return Cargo;
	}

	/** Moves the cargo where the frame's flight took it and ticks once, as the world's tick would. */
	void FlyCargoTo(ACargoActor* Cargo, const FVector& LocationCm)
	{
		Cargo->SetActorLocation(LocationCm, false, nullptr, ETeleportType::TeleportPhysics);
		Cargo->Tick(1.f / 60.f);
	}

	/** A 400 cm planet at the origin with a 600 cm capture sphere. */
	APlanet* SpawnCapturingPlanet()
	{
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 400.f);
		if (!Planet)
		{
			return nullptr;
		}
		// Off the shared asset, so a retuned DA_PlanetCapture cannot move these numbers.
		Planet->CaptureSettings = nullptr;
		Planet->CaptureOverrides.bOverride_CaptureRadiusScale = true;
		Planet->CaptureOverrides.CaptureRadiusScale = 600.f / Planet->GetBodyRadiusCm();
		return Planet;
	}

	/** The deliveries in the score's notices so far. */
	int32 CountDeliveries(USKKBScoreComponent* Score)
	{
		const FSKKBScoreDrain Drain = Score->TakeNotices();
		return Algo::CountIf(Drain.Notices, [](const FSKKBScoreNotice& Notice)
		{
			return Notice.Type == FSKKBScoreNotice::EType::Event && Notice.Event.Kind == ESKKBScoreEventKind::Delivery;
		});
	}

END_DEFINE_SPEC(FCargoBreakingSpec)

void FCargoBreakingSpec::Define()
{
	BeforeEach([this]()
	{
		World = SKKBScoreTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		Ship = SKKBScoreTest::SpawnShip(World);
		TestNotNull(TEXT("the ship"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			if (bHasWorldContext) GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		bHasWorldContext = false;
		World = nullptr;
		Ship = nullptr;
	});

	It("breaks a rock on its flight path and is spent", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(150.0, 0.0, 0.0), 50.f);
		ACargoActor* Cargo = LaunchCargoAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("the rock"), Rock) || !TestNotNull(TEXT("the cargo"), Cargo))
		{
			return;
		}

		FlyCargoTo(Cargo, FVector(300.0, 0.0, 0.0));

		TestTrue(TEXT("the rock on the segment broke"), Rock->IsBroken());
		TestTrue(TEXT("the cargo is spent on it"), Cargo->IsActorBeingDestroyed());
	});

	It("sweeps after a moving belt in a world tick", [this]()
	{
		if (!World) return;
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		bHasWorldContext = true;
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		const FTransform Transform = FTransform::Identity;
		ASKKBAsteroidBelt* Belt = World->SpawnActorDeferred<ASKKBAsteroidBelt>(ASKKBAsteroidBelt::StaticClass(), Transform);
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Count = 1;
		Belt->InnerRadiusCm = Belt->OuterRadiusCm = 1000.f;
		Belt->HalfHeightCm = 0.f;
		Belt->DenseArcCount = Belt->DenseArcRocks = 1;
		Belt->Sizes.SetNum(1);
		Belt->Sizes[0].RadiusCm = 50.f;
		Belt->Sizes[0].Weight = 1.f;
		Belt->OrbitPeriodS = 1.f;
		Belt->FinishSpawning(Transform);
		Belt->DispatchBeginPlay();
		if (!TestEqual(TEXT("one moving rock"), Belt->GetRocks().Num(), 1)) return;
		ASKKBAsteroid* Rock = Belt->GetRocks()[0];
		const FVector Target = FQuat(FVector::UpVector, UE_HALF_PI).RotateVector(Rock->GetActorLocation());
		ACargoActor* Cargo = LaunchCargoAt(Target - FVector(300, 0, 0));
		if (!TestNotNull(TEXT("cargo"), Cargo)) return;
		Cargo->DispatchBeginPlay();
		Cargo->bSpentOnBreak = false;
		TestEqual(TEXT("cargo tick waits for physics and belt"), Cargo->PrimaryActorTick.TickGroup.GetValue(), TG_PostPhysics);
		Cargo->SetActorLocation(Target + FVector(300, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
		World->Tick(LEVELTICK_All, 0.25f);
		TestTrue(TEXT("belt reached the new pose"), Rock->GetActorLocation().Equals(Target, 1.0));
		TestTrue(TEXT("the world tick sweep breaks the moved rock"), Rock->Breakable->IsBroken());
	});

	It("keeps flying when nothing is hit", [this]()
	{
		ACargoActor* Cargo = LaunchCargoAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("the cargo"), Cargo))
		{
			return;
		}

		FlyCargoTo(Cargo, FVector(300.0, 0.0, 0.0));

		TestTrue(TEXT("still flying"), Cargo->GetState() == ECargoState::Flying);
		TestFalse(TEXT("not destroyed"), Cargo->IsActorBeingDestroyed());
	});

	It("is spent before a planet can capture it", [this]()
	{
		APlanet* Planet = SpawnCapturingPlanet();
		USKKBBreakableComponent* Rock = SpawnRock(FVector(-550.0, 0.0, 0.0), 50.f);
		USKKBScoreComponent* Score = Ship ? Ship->GetScoreComponent() : nullptr;
		if (!TestNotNull(TEXT("the planet"), Planet) || !TestNotNull(TEXT("the rock"), Rock)
			|| !TestNotNull(TEXT("the ship's score"), Score))
		{
			return;
		}
		Score->SetTuningForTest(SKKBScoreTest::MakeTestTuning(Ship));

		// Launched outside the 600 cm capture sphere; the frame's segment to 500 cm inside it crosses the rock too.
		ACargoActor* Cargo = LaunchCargoAt(FVector(-700.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("the cargo"), Cargo))
		{
			return;
		}
		FlyCargoTo(Cargo, FVector(-500.0, 0.0, 0.0));

		TestTrue(TEXT("the rock on the segment broke"), Rock->IsBroken());
		TestTrue(TEXT("the cargo is spent on it"), Cargo->IsActorBeingDestroyed());
		TestTrue(TEXT("never absorbed"), Cargo->GetState() != ECargoState::Absorbed);

		// The destroyed cargo is gone; the frames after the break cannot carry it into the planet or deliver it.
		Score->StepForTest(SKKBScoreTest::MakeSample(Ship->GetActorLocation()), 0.1f);
		Score->StepForTest(SKKBScoreTest::MakeSample(Ship->GetActorLocation()), 0.1f);
		TestEqual(TEXT("no delivery"), CountDeliveries(Score), 0);
	});

	It("keeps flying after a break when not spent on breaks", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(150.0, 0.0, 0.0), 50.f);
		ACargoActor* Cargo = LaunchCargoAt(FVector::ZeroVector);
		if (!TestNotNull(TEXT("the rock"), Rock) || !TestNotNull(TEXT("the cargo"), Cargo))
		{
			return;
		}
		Cargo->bSpentOnBreak = false;

		FlyCargoTo(Cargo, FVector(300.0, 0.0, 0.0));

		TestTrue(TEXT("the rock on the segment broke"), Rock->IsBroken());
		TestTrue(TEXT("still flying"), Cargo->GetState() == ECargoState::Flying);
		TestFalse(TEXT("not destroyed"), Cargo->IsActorBeingDestroyed());
	});

	It("does not break rocks while floating or held", [this]()
	{
		USKKBBreakableComponent* Rock = SpawnRock(FVector(200.0, 0.0, 0.0), 50.f);
		if (!TestNotNull(TEXT("the rock"), Rock))
		{
			return;
		}

		ACargoActor* Held = World->SpawnActor<ACargoActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("the held cargo"), Held))
		{
			return;
		}
		Held->SetInstigator(Ship);
		Held->SetActorLocation(FVector(400.0, 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		Held->Tick(1.f / 60.f);
		TestTrue(TEXT("still held"), Held->GetState() == ECargoState::Held);
		TestFalse(TEXT("the held cargo breaks nothing"), Rock->IsBroken());

		ACargoActor* Floating = World->SpawnActor<ACargoActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("the floating cargo"), Floating))
		{
			return;
		}
		FCargoOrbit StayHere;
		StayHere.CentreCm = FVector::ZeroVector;
		Floating->StartFloating(StayHere);
		Floating->SetActorLocation(FVector(400.0, 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		Floating->Tick(1.f / 60.f);
		TestTrue(TEXT("still floating"), Floating->GetState() == ECargoState::Floating);
		TestFalse(TEXT("the floating cargo breaks nothing"), Rock->IsBroken());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
