#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Cargo/CargoActor.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarCollision.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"

BEGIN_DEFINE_SPEC(FStellarPlanetBaseSpec, "SKKB.Stellar.PlanetBase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* Sphere = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
END_DEFINE_SPEC(FStellarPlanetBaseSpec)

void FStellarPlanetBaseSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		PlanetVisual.Reset();
		Sphere = nullptr;
	});

	It("keeps collision outside the scaled mesh and applies world radii once", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		USphereComponent* Collision = Planet->FindComponentByClass<USphereComponent>();
		PlanetVisual->ApplyTo(*Planet);
		FPlanetSpawnParams Params;
		Params.PlanetId = TEXT("planet-5");
		Params.Scale = 2.f;
		Params.CollisionScale = 1.5f;
		Params.TimeScale = 3.f;
		Params.OrbitalSpeedDegS = 7.f;
		Params.SpinAxis = FVector::RightVector;
		Params.SpinSpeedDegS = -12.f;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		const float Radius = static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("identity"), Planet->PlanetId, Params.PlanetId);
		TestEqual(TEXT("time scale"), Planet->TimeScale, Params.TimeScale);
		TestEqual(TEXT("orbital speed"), Planet->OrbitalSpeedDegS, Params.OrbitalSpeedDegS);
		TestEqual(TEXT("spin axis"), Planet->SpinAxis, Params.SpinAxis);
		TestEqual(TEXT("spin speed"), Planet->SpinSpeedDegS, Params.SpinSpeedDegS);
		TestEqual(TEXT("body radius"), Planet->GetBodyRadiusCm(), 2.f * Radius);
		TestEqual(TEXT("collision radius"), Planet->GetCollisionRadiusCm(), 3.f * Radius);
		TestEqual(TEXT("physical collision radius"), Collision->GetScaledSphereRadius(), 3.f * Radius);
		TestEqual(TEXT("collision parent"), Collision->GetAttachParent(), Planet->GetRootComponent());
		TestEqual(TEXT("pivot parent"), Mesh->GetAttachParent()->GetAttachParent(), Planet->GetRootComponent());
		TestEqual(TEXT("pivot name"), Mesh->GetAttachParent()->GetFName(), FName(TEXT("RotationPivot")));
		TestEqual(TEXT("mesh scale"), Mesh->GetRelativeScale3D(), FVector(2.f));
		TestEqual(TEXT("collision scale"), Collision->GetComponentScale(), FVector::OneVector);
		TestEqual(TEXT("profile"), Collision->GetCollisionProfileName(), StellarCollision::ProfileName);
		TestEqual(TEXT("object type"), Collision->GetCollisionObjectType(), StellarCollision::Channel);
		TestEqual(TEXT("collision getter"), Planet->GetCollisionSphere(), Collision);
		for (ECollisionChannel Channel : {ECC_Camera, ECC_Visibility, ECC_WorldStatic, ECC_Pawn, ECC_PhysicsBody})
			TestEqual(TEXT("blocks channel"), Collision->GetCollisionResponseToChannel(Channel), ECR_Block);
		TestEqual(TEXT("ignores Cargo"), Collision->GetCollisionResponseToChannel(ACargoActor::CollisionChannel), ECR_Ignore);
		TestFalse(TEXT("no overlaps"), Collision->GetGenerateOverlapEvents());
		TestEqual(TEXT("visual mesh has no collision"), Mesh->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestTrue(TEXT("mesh bounds centered"), Mesh->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
	});

	It("restores orbit placement scale and collision after construction reruns", [this]()
	{
		if (!Sphere) return;
		AStellarOrbitActor* Orbit = World->SpawnActor<AStellarOrbitActor>(FVector(300, -800, 400), FRotator(30, 20, 10));
		FOrbitDefinition Definition;
		Definition.Shape = EStellarOrbitShape::Ellipse;
		Definition.SemiMajorAxis = 4000.f;
		Definition.SemiMinorAxis = 2000.f;
		Orbit->InitializeFromDefinition(Definition, nullptr);
		const FTransform SpawnTransform(FRotator(10, 40, 20), FVector(1, 2, 3), FVector(5.f));
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), SpawnTransform);
		PlanetVisual->ApplyTo(*Planet);
		FPlanetSpawnParams Params;
		Params.Orbit = Orbit;
		Params.InitialPhaseDeg = 73.f;
		Params.Scale = 2.f;
		Params.CollisionScale = 1.5f;
		Planet->InitializeFromSystem(Params);
		const FVector Expected = Orbit->GetOrbitPosition(73.f);
		Planet->FinishSpawning(SpawnTransform);
		TestTrue(TEXT("placed on the orbit by construction"), Planet->GetActorLocation().Equals(Expected, 0.01));
		Planet->SetActorLocation(FVector(-900, 200, 600));
		Planet->SetActorScale3D(FVector(4.f));
		Planet->RerunConstructionScripts();
		USphereComponent* Collision = Planet->FindComponentByClass<USphereComponent>();
		const UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		TestEqual(TEXT("orbit retained"), Planet->Orbit.Get(), Orbit);
		TestTrue(TEXT("reconstructed placement"), Planet->GetActorLocation().Equals(Expected, 0.01));
		TestEqual(TEXT("actor scale fixed"), Planet->GetActorScale3D(), FVector::OneVector);
		TestEqual(TEXT("reconstructed mesh scale"), Mesh->GetRelativeScale3D(), FVector(2.f));
		TestEqual(TEXT("reconstructed radius"), Collision->GetScaledSphereRadius(),
			3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		TestTrue(TEXT("rotated mesh centered"), Mesh->Bounds.Origin.Equals(Expected, 0.01));
	});

	It("scales a star while preserving its system supplied location and rotation", [this]()
	{
		if (!Sphere) return;
		const FTransform Transform(FRotator(20, 35, 10), FVector(900, 800, 700), FVector(4.f));
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Transform);
		UStaticMeshComponent* Mesh = Star->FindComponentByClass<UStaticMeshComponent>();
		Mesh->SetStaticMesh(Sphere);
		FStarSpawnParams Params;
		Params.StarId = TEXT("star-2");
		Params.Scale = 3.f;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Transform);
		Star->RerunConstructionScripts();
		Mesh = Star->FindComponentByClass<UStaticMeshComponent>();
		TestEqual(TEXT("identity"), Star->StarId, Params.StarId);
		TestEqual(TEXT("body radius"), Star->GetBodyRadiusCm(), 3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		TestTrue(TEXT("location retained"), Star->GetActorLocation().Equals(Transform.GetLocation(), 0.01));
		TestTrue(TEXT("rotation retained"), Star->GetActorQuat().Equals(Transform.GetRotation(), 0.001));
		TestEqual(TEXT("actor scale fixed"), Star->GetActorScale3D(), FVector::OneVector);
		TestEqual(TEXT("mesh scale"), Mesh->GetRelativeScale3D(), FVector(3.f));
		TestEqual(TEXT("mesh pivot on the root"), Mesh->GetAttachParent()->GetAttachParent(), Star->GetRootComponent());
		TestTrue(TEXT("mesh centered"), Mesh->Bounds.Origin.Equals(Star->GetActorLocation(), 0.01));
		const USphereComponent* Collision = Star->FindComponentByClass<USphereComponent>();
		TestEqual(TEXT("star collision radius"), Collision->GetScaledSphereRadius(), Star->GetBodyRadiusCm());
		TestEqual(TEXT("star collision profile"), Collision->GetCollisionProfileName(), StellarCollision::ProfileName);
		TestEqual(TEXT("star object type"), Collision->GetCollisionObjectType(), StellarCollision::Channel);
		TestTrue(TEXT("star collision getter"), Star->GetCollisionSphere() == Collision);
		for (ECollisionChannel Channel : {ECC_Camera, ECC_Visibility, ECC_WorldStatic, ECC_Pawn, ECC_PhysicsBody})
			TestEqual(TEXT("star blocks channel"), Collision->GetCollisionResponseToChannel(Channel), ECR_Block);
		TestEqual(TEXT("star ignores Cargo"), Collision->GetCollisionResponseToChannel(ACargoActor::CollisionChannel), ECR_Ignore);
		TestEqual(TEXT("star collision parent"), Collision->GetAttachParent(), Star->GetRootComponent());
	});

	It("uses the stellar profile in each stellar Blueprint default", [this]()
	{
		for (const TCHAR* Path : {TEXT("/Game/Stellar/BP_Planet.BP_Planet_C"), TEXT("/Game/Stellar/BP_Star.BP_Star_C"), TEXT("/Game/Stellar/BP_Star_Crystal.BP_Star_Crystal_C"), TEXT("/Game/Stellar/BP_Star_Lava.BP_Star_Lava_C"), TEXT("/Game/Stellar/BP_Star_NeonStar.BP_Star_NeonStar_C"), TEXT("/Game/Stellar/BP_Star_PilotCat.BP_Star_PilotCat_C")})
		{
			UClass* Class = LoadClass<AActor>(nullptr, Path);
			if (!TestNotNull(Path, Class)) continue;
			const AActor* StellarCDO = Class->GetDefaultObject<AActor>();
			const APlanet* Planet = Cast<APlanet>(StellarCDO);
			const AStar* Star = Cast<AStar>(StellarCDO);
			const USphereComponent* Component = Planet ? Planet->GetCollisionSphere() : Star ? Star->GetCollisionSphere() : nullptr;
			if (TestNotNull(Path, Component)) TestEqual(Path, Component->GetCollisionProfileName(), StellarCollision::ProfileName);
		}
	});

	It("sizes the capture sphere and impulse shell from the body, outside the spin pivot", [this]()
	{
		if (!Sphere) return;
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		PlanetVisual->ApplyTo(*Planet);
		Planet->CaptureOverrides.bOverride_CaptureRadiusScale = true;
		Planet->CaptureOverrides.CaptureRadiusScale = 1.5f;
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.SpinSpeedDegS = 90.f;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		const float BodyRadius = Planet->GetBodyRadiusCm();
		TestEqual(TEXT("capture radius"), Planet->GetCaptureRadius(), 1.5f * BodyRadius);
		TestEqual(TEXT("capture sphere radius"), Planet->CaptureSphere->GetScaledSphereRadius(), 1.5f * BodyRadius);
		TestEqual(TEXT("capture sphere parent"), Planet->CaptureSphere->GetAttachParent(), Planet->GetRootComponent());
		TestTrue(TEXT("impulse mesh is the body mesh"), Planet->ImpulseShell->GetStaticMesh() == Sphere);
		TestEqual(TEXT("impulse shell parent"), Planet->ImpulseShell->GetAttachParent(), Planet->GetRootComponent());
		TestEqual(TEXT("impulse shell scale"), Planet->ImpulseShell->GetRelativeScale3D(), FVector(2.f * 1.01f));
		TestFalse(TEXT("impulse hidden until a hit"), Planet->ImpulseShell->IsVisible());
		Planet->CaptureOverrides.CaptureRadiusScale = 0.f;
		TestFalse(TEXT("a zero scale turns the capture off"), Planet->CanCapture());
	});

	It("centers an offset mesh independently of an engine asset pivot", [this]()
	{
		TestEqual(TEXT("scaled offset"), StellarOrbitMath::CenteredMeshOffset(FVector(10, 0, -5), 2.f), FVector(-20, 0, 10));
	});

	It("gives the surface material the normalised spin axis as its pole, and +Z for a zero axis", [this]()
	{
		if (!Sphere) return;
		const auto PoleOf = [this](const FVector& SpinAxis)
		{
			APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
			PlanetVisual->ApplyTo(*Planet);
			FPlanetSpawnParams Params;
			Params.SpinAxis = SpinAxis;
			Planet->InitializeFromSystem(Params);
			Planet->FinishSpawning(FTransform::Identity);
			const TArray<float>& Data = Planet->FindComponentByClass<UStaticMeshComponent>()->GetCustomPrimitiveData().Data;
			return Data.Num() >= 3 ? FVector(Data[0], Data[1], Data[2]) : FVector::ZeroVector;
		};
		TestEqual(TEXT("normalised axis"), PoleOf(FVector(0, 2, 0)), FVector::RightVector);
		TestEqual(TEXT("zero axis"), PoleOf(FVector::ZeroVector), FVector::UpVector);
	});

	It("drops a mesh not taken from a visual definition, returns zero radii, and preserves unbound placement", [this]()
	{
		APlanet* Planet = World->SpawnActor<APlanet>(FVector(100, 200, 300), FRotator::ZeroRotator);
		Planet->VisualDefinition = nullptr;
		Planet->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Sphere);
		Planet->InitializeFromSystem(FPlanetSpawnParams());
		Planet->RerunConstructionScripts();
		TestNull(TEXT("no mesh"), Planet->FindComponentByClass<UStaticMeshComponent>()->GetStaticMesh());
		TestEqual(TEXT("body radius"), Planet->GetBodyRadiusCm(), 0.f);
		TestEqual(TEXT("collision radius"), Planet->GetCollisionRadiusCm(), 0.f);
		TestEqual(TEXT("physical radius"), Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 0.f);
		TestEqual(TEXT("unbound location"), Planet->GetActorLocation(), FVector(100, 200, 300));
		AStar* Star = World->SpawnActor<AStar>();
		Star->InitializeFromSystem(FStarSpawnParams());
		TestEqual(TEXT("star radius"), Star->GetBodyRadiusCm(), 0.f);
	});
}

#endif
