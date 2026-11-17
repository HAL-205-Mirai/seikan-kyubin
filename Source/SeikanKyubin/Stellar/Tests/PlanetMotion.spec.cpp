#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"

BEGIN_DEFINE_SPEC(FStellarPlanetMotionSpec, "SKKB.Stellar.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* Sphere = nullptr;
	AStellarOrbitActor* Orbit = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;

	APlanet* BeginPlanet(float InitialPhaseDeg, float OrbitalSpeedDegS, float TimeScale)
	{
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		PlanetVisual->ApplyTo(*Planet);
		FPlanetSpawnParams Params;
		Params.Orbit = Orbit;
		Params.TimeScale = TimeScale;
		Params.InitialPhaseDeg = InitialPhaseDeg;
		Params.OrbitalSpeedDegS = OrbitalSpeedDegS;
		Params.SpinSpeedDegS = 30.f;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		Planet->DispatchBeginPlay();
		return Planet;
	}

	FQuat PivotRotation(const APlanet& Planet) const
	{
		return Planet.FindComponentByClass<UStaticMeshComponent>()->GetAttachParent()->GetRelativeRotation().Quaternion();
	}
END_DEFINE_SPEC(FStellarPlanetMotionSpec)

void FStellarPlanetMotionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		Orbit = World->SpawnActor<AStellarOrbitActor>(FVector(300, -800, 400), FRotator(30, 20, 10));
		FOrbitDefinition Definition;
		Definition.Shape = EStellarOrbitShape::Ellipse;
		Definition.SemiMajorAxis = 4000.f;
		Definition.SemiMinorAxis = 2000.f;
		Orbit->InitializeFromDefinition(Definition, nullptr);
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		PlanetVisual.Reset();
		Sphere = nullptr;
		Orbit = nullptr;
	});

	It("moves planets sharing an orbit by their own phase and speed", [this]()
	{
		APlanet* Slow = BeginPlanet(0.f, 30.f, 1.f);
		APlanet* Fast = BeginPlanet(180.f, 60.f, 1.f);
		TestTrue(TEXT("moving planet ticks"), Slow->IsActorTickEnabled());
		Slow->Tick(1.f);
		Fast->Tick(1.f);
		TestTrue(TEXT("slow planet"), Slow->GetActorLocation().Equals(Orbit->GetOrbitPosition(30.f), 0.01));
		TestTrue(TEXT("fast planet"), Fast->GetActorLocation().Equals(Orbit->GetOrbitPosition(240.f), 0.01));
		TestTrue(TEXT("spin on the pivot"), PivotRotation(*Slow).Equals(FQuat(FVector::UpVector, FMath::DegreesToRadians(30.0)), 0.0001));
	});

	It("scales elapsed time by the definition time scale", [this]()
	{
		APlanet* Doubled = BeginPlanet(10.f, 25.f, 2.f);
		APlanet* Normal = BeginPlanet(10.f, 25.f, 1.f);
		Doubled->Tick(1.f);
		Normal->Tick(1.f);
		Normal->Tick(1.f);
		TestTrue(TEXT("same orbit position"), Doubled->GetActorLocation().Equals(Normal->GetActorLocation(), 0.01));
		TestTrue(TEXT("same spin"), PivotRotation(*Doubled).Equals(PivotRotation(*Normal), 0.0001));
	});

	It("leaves a planet with zero time scale still and without a tick", [this]()
	{
		APlanet* Still = BeginPlanet(73.f, 25.f, 0.f);
		TestFalse(TEXT("tick disabled"), Still->IsActorTickEnabled());
		TestTrue(TEXT("initial phase"), Still->GetActorLocation().Equals(Orbit->GetOrbitPosition(73.f), 0.01));
		TestTrue(TEXT("no spin"), PivotRotation(*Still).Equals(FQuat::Identity, 0.0001));
	});
}

#endif
