#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "Cargo/CargoActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPlanetCaptureSpec, "SeikanKyubin.Stellar.PlanetCapture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** A 400 cm planet at the origin with a 600 cm capture sphere. */
	APlanet* SpawnPlanet()
	{
		APlanet* Planet = SeikanScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 400.f);
		// Off the shared asset, so a retuned DA_PlanetCapture cannot move these numbers.
		Planet->CaptureSettings = nullptr;
		Planet->CaptureOverrides.bOverride_CaptureRadiusScale = true;
		Planet->CaptureOverrides.CaptureRadiusScale = 600.f / Planet->GetBodyRadiusCm();
		return Planet;
	}

	/** A test world steps no physics, so the cargo stays where it was launched and only its tick moves it. */
	ACargoActor* LaunchCargoAt(const FVector& Location, const FVector& AimPoint)
	{
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(Location, FRotator::ZeroRotator);
		TestTrue(TEXT("launched"), Cargo->Launch(AimPoint, FVector::ZeroVector));
		return Cargo;
	}

	/** Launched outside the 600 cm capture sphere at the centre, then put at Location as if it had flown there. */
	ACargoActor* FlyCargoInto(const FVector& Location)
	{
		ACargoActor* Cargo = LaunchCargoAt(FVector(700.0, 0.0, 0.0), FVector::ZeroVector);
		Cargo->SetActorLocation(Location);
		return Cargo;
	}

	void TickActor(AActor* Actor, const float DeltaSeconds)
	{
		Actor->Tick(DeltaSeconds);
	}

END_DEFINE_SPEC(FPlanetCaptureSpec)

void FPlanetCaptureSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("flies a launched cargo into the planet at its launch speed and destroys it on the surface", [this]()
	{
		SpawnPlanet();
		ACargoActor* Cargo = FlyCargoInto(FVector(500.0, 0.0, 0.0));
		const double LaunchSpeed = Cargo->GetVelocity().Size();

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);

		TickActor(Cargo, 0.005f);
		TestEqual(TEXT("moved at the launch speed"), Cargo->GetActorLocation().X, 500.0 - LaunchSpeed * 0.005, 1.0);
		TestTrue(TEXT("mesh shrinks"), Cargo->GetMesh()->GetRelativeScale3D().X < 1.0);

		TickActor(Cargo, 1.f);
		TestTrue(TEXT("destroyed on the surface"), !IsValid(Cargo));
	});

	It("slows a cargo no further than the minimum speed, so it still reaches the surface", [this]()
	{
		APlanet* Planet = SpawnPlanet();
		Planet->CaptureOverrides.bOverride_AccelerationCmS2 = true;
		Planet->CaptureOverrides.AccelerationCmS2 = -1.e6f;
		Planet->CaptureOverrides.bOverride_MinimumSpeedCmS = true;
		Planet->CaptureOverrides.MinimumSpeedCmS = 300.f;
		ACargoActor* Cargo = FlyCargoInto(FVector(500.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TickActor(Cargo, 0.1f);
		TestEqual(TEXT("moved at the minimum speed"), Cargo->GetActorLocation().X, 500.0 - 300.0 * 0.1, 1.0);

		TickActor(Cargo, 0.3f);
		TestTrue(TEXT("destroyed on the surface"), !IsValid(Cargo));
	});

	It("catches a flight segment that steps over the sphere in one tick", [this]()
	{
		SpawnPlanet();
		ACargoActor* Cargo = LaunchCargoAt(FVector(-2000.0, 0.0, 0.0), FVector(2000.0, 0.0, 0.0));
		Cargo->SetActorLocation(FVector(2000.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);
	});

	It("does not capture a cargo launched inside the capture sphere that flies past the body", [this]()
	{
		SpawnPlanet();
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector(500.0, 1000.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed at the launch point"), Cargo->GetState() != ECargoState::Absorbed);

		Cargo->SetActorLocation(FVector(500.0, 1000.0, 0.0));
		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed after flying past"), Cargo->GetState() != ECargoState::Absorbed);
	});

	It("captures a cargo launched inside the capture sphere once it reaches the body", [this]()
	{
		SpawnPlanet();
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);
		Cargo->SetActorLocation(FVector(300.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);
	});

	It("leaves a free cargo inside the capture sphere alone", [this]()
	{
		SpawnPlanet();
		ACargoActor* Free = World->SpawnActor<ACargoActor>(FVector(500.0, 0.0, 0.0), FRotator::ZeroRotator);
		FCargoOrbit StayHere;
		StayHere.CentreCm = Free->GetActorLocation();
		Free->StartFloating(StayHere);

		TickActor(Free, 0.1f);
		TestTrue(TEXT("still floating"), Free->GetState() == ECargoState::Floating);
	});

	It("scales the capture radius with the planet radius", [this]()
	{
		APlanet* Planet = SeikanScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 1000.f);
		Planet->CaptureSettings = nullptr;
		TestEqual(TEXT("radius"), Planet->GetCaptureRadius(),
			1000.f * GetDefault<UPlanetCaptureSettings>()->Tuning.CaptureRadiusScale, 0.01f);
	});

	It("replaces only the ticked values of the shared settings", [this]()
	{
		UPlanetCaptureSettings* Shared = NewObject<UPlanetCaptureSettings>();
		Shared->Tuning.ImpulseDurationS = 3.f;
		Shared->Tuning.ImpulseWidthDeg = 7.f;
		APlanet* Planet = SpawnPlanet();
		Planet->CaptureSettings = Shared;
		Planet->CaptureOverrides.bOverride_ImpulseWidthDeg = true;
		Planet->CaptureOverrides.ImpulseWidthDeg = 2.f;
		Planet->CaptureOverrides.ImpulseDurationS = 9.f;

		const FPlanetCaptureTuning Tuning = Planet->GetCaptureTuning();
		TestEqual(TEXT("ticked value replaced"), Tuning.ImpulseWidthDeg, 2.f);
		TestEqual(TEXT("unticked value shared"), Tuning.ImpulseDurationS, 3.f);
	});

	It("shows the surface impulse at the hit direction with the tuning's numbers", [this]()
	{
		APlanet* Planet = SpawnPlanet();
		Planet->CaptureOverrides.bOverride_ImpulseMaxAngleDeg = true;
		Planet->CaptureOverrides.ImpulseMaxAngleDeg = 30.f;
		Planet->PlayImpulse(FVector(0.0, 1.0, 0.0));

		const TArray<float>& Data = Planet->ImpulseShell->GetCustomPrimitiveData().Data;
		TestTrue(TEXT("shown"), Planet->ImpulseShell->IsVisible());
		TestTrue(TEXT("seven data slots"), Data.Num() >= 7);
		if (Data.Num() >= 7)
		{
			TestEqual(TEXT("hit direction Y"), Data[1], 1.f);
			TestEqual(TEXT("max angle in radians"), Data[5], FMath::DegreesToRadians(30.f), 1.e-4f);
		}
	});

	It("counts one delivery on the launching ship's score when the cargo reaches the surface", [this]()
	{
		SpawnPlanet();
		ASeikanShipPawn* Ship = World->SpawnActor<ASeikanShipPawn>(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator);
		USeikanScoreComponent* Score = Ship->GetScoreComponent();
		Score->SetTuningForTest(SeikanScoreTest::MakeTestTuning(Ship));
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(FVector(700.0, 0.0, 0.0), FRotator::ZeroRotator);
		Cargo->SetInstigator(Ship);
		TestTrue(TEXT("launched"), Cargo->Launch(FVector::ZeroVector, FVector::ZeroVector));
		Cargo->SetActorLocation(FVector(500.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TickActor(Cargo, 1.f);
		TestTrue(TEXT("destroyed on the surface"), !IsValid(Cargo));

		Score->StepForTest(SeikanScoreTest::MakeSample(Ship->GetActorLocation()), 0.1f);
		const FSeikanScoreDrain Drain = Score->TakeNotices();
		const int32 Deliveries = Algo::CountIf(Drain.Notices, [](const FSeikanScoreNotice& Notice)
		{
			return Notice.Type == FSeikanScoreNotice::EType::Event && Notice.Event.Kind == ESeikanScoreEventKind::Delivery;
		});
		TestEqual(TEXT("one delivery"), Deliveries, 1);
	});

	It("never captures with a star", [this]()
	{
		SeikanScoreTest::SpawnScoreTestStar(World, FVector::ZeroVector, 400.f);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed"), Cargo->GetState() != ECargoState::Absorbed);
	});
}

#endif
