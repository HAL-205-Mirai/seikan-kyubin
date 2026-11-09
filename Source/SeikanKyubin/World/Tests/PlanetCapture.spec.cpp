#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "Cargo/CargoActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "World/PlanetActor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPlanetCaptureSpec, "SeikanKyubin.World.PlanetCapture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	APlanetActor* SpawnPlanet(const bool bIsStar)
	{
		APlanetActor* Planet = World->SpawnActor<APlanetActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Planet->bIsStar = bIsStar;
		// Off the shared asset, so a retuned DA_PlanetCapture cannot move these numbers.
		Planet->CaptureSettings = nullptr;
		Planet->CaptureOverrides.bOverride_CaptureRadiusScale = true;
		Planet->CaptureOverrides.CaptureRadiusScale = 600.f / Planet->VisualRadius;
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
		SpawnPlanet(false);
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
		APlanetActor* Planet = SpawnPlanet(false);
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
		SpawnPlanet(false);
		ACargoActor* Cargo = LaunchCargoAt(FVector(-2000.0, 0.0, 0.0), FVector(2000.0, 0.0, 0.0));
		Cargo->SetActorLocation(FVector(2000.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);
	});

	It("does not capture a cargo launched inside the capture sphere that flies past the body", [this]()
	{
		SpawnPlanet(false);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector(500.0, 1000.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed at the launch point"), Cargo->GetState() != ECargoState::Absorbed);

		Cargo->SetActorLocation(FVector(500.0, 1000.0, 0.0));
		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed after flying past"), Cargo->GetState() != ECargoState::Absorbed);
	});

	It("captures a cargo launched inside the capture sphere once it reaches the body", [this]()
	{
		SpawnPlanet(false);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);
		Cargo->SetActorLocation(FVector(300.0, 0.0, 0.0));

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);
	});

	It("leaves a free cargo inside the capture sphere alone", [this]()
	{
		SpawnPlanet(false);
		ACargoActor* Free = World->SpawnActor<ACargoActor>(FVector(500.0, 0.0, 0.0), FRotator::ZeroRotator);
		FCargoOrbit StayHere;
		StayHere.CentreCm = Free->GetActorLocation();
		Free->StartFloating(StayHere);

		TickActor(Free, 0.1f);
		TestTrue(TEXT("still floating"), Free->GetState() == ECargoState::Floating);
	});

	It("scales the capture radius with the planet radius", [this]()
	{
		APlanetActor* Planet = World->SpawnActor<APlanetActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Planet->CaptureSettings = nullptr;
		Planet->VisualRadius = 1000.f;
		TestEqual(TEXT("radius"), Planet->GetCaptureRadius(),
			1000.f * GetDefault<UPlanetCaptureSettings>()->Tuning.CaptureRadiusScale, 0.01f);
	});

	It("replaces only the ticked values of the shared settings", [this]()
	{
		UPlanetCaptureSettings* Shared = NewObject<UPlanetCaptureSettings>();
		Shared->Tuning.ImpulseDurationS = 3.f;
		Shared->Tuning.ImpulseWidthDeg = 7.f;
		APlanetActor* Planet = World->SpawnActor<APlanetActor>(FVector::ZeroVector, FRotator::ZeroRotator);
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
		APlanetActor* Planet = SpawnPlanet(false);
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
		SpawnPlanet(false);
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

	It("never captures with the star", [this]()
	{
		SpawnPlanet(true);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed"), Cargo->GetState() != ECargoState::Absorbed);
	});
}

#endif
