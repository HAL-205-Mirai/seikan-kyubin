#include "Misc/AutomationTest.h"

#include "Cargo/CargoActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "World/PlanetActor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPlanetCaptureSpec, "SeikanKyubin.World.PlanetCapture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	APlanetActor* SpawnPlanet(const bool bIsStar)
	{
		APlanetActor* Planet = World->SpawnActor<APlanetActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Planet->bIsStar = bIsStar;
		Planet->CaptureRadius = 600.f;
		Planet->AbsorbDurationS = 0.5f;
		return Planet;
	}

	/** A test world steps no physics, so the cargo stays where it was launched and only its tick moves it. */
	ACargoActor* LaunchCargoAt(const FVector& Location, const FVector& AimPoint)
	{
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(Location, FRotator::ZeroRotator);
		TestTrue(TEXT("launched"), Cargo->Launch(AimPoint, FVector::ZeroVector));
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

	It("pulls a launched cargo inside the capture sphere to the centre, then destroys it", [this]()
	{
		APlanetActor* Planet = SpawnPlanet(false);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("absorbed"), Cargo->GetState() == ECargoState::Absorbed);

		TickActor(Cargo, Planet->AbsorbDurationS * 0.5f);
		TestTrue(TEXT("halfway is closer than the start"), Cargo->GetActorLocation().Size() < 500.0);
		TestTrue(TEXT("mesh shrinks"), Cargo->GetMesh()->GetRelativeScale3D().X < 1.0);

		TickActor(Cargo, Planet->AbsorbDurationS);
		TestTrue(TEXT("destroyed on arrival"), !IsValid(Cargo));
	});

	It("catches a flight segment that steps over the sphere in one tick", [this]()
	{
		SpawnPlanet(false);
		ACargoActor* Cargo = LaunchCargoAt(FVector(-2000.0, 0.0, 0.0), FVector(2000.0, 0.0, 0.0));
		Cargo->SetActorLocation(FVector(2000.0, 0.0, 0.0));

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

	It("never captures with the star", [this]()
	{
		SpawnPlanet(true);
		ACargoActor* Cargo = LaunchCargoAt(FVector(500.0, 0.0, 0.0), FVector::ZeroVector);

		TickActor(Cargo, 0.f);
		TestTrue(TEXT("not absorbed"), Cargo->GetState() != ECargoState::Absorbed);
	});
}

#endif
