#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetVisualDefinition.h"

BEGIN_DEFINE_SPEC(FPlanetVisualDefinitionSpec, "SeikanKyubin.Stellar.VisualDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* Sphere = nullptr;
	UPlanetVisualDefinition* Visual = nullptr;
END_DEFINE_SPEC(FPlanetVisualDefinitionSpec)

void FPlanetVisualDefinitionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		Visual = NewObject<UPlanetVisualDefinition>();
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Sphere = nullptr;
		Visual = nullptr;
	});

	It("loads current mesh bounds without retaining a radius cache", [this]()
	{
		if (!Sphere) return;
		TestFalse(TEXT("missing mesh has no bounds"), Visual->LoadMeshBounds().IsSet());
		Visual->PrimaryMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		const TOptional<FBoxSphereBounds> Bounds = Visual->LoadMeshBounds();
		if (!TestTrue(TEXT("sphere bounds available"), Bounds.IsSet())) return;
		TestEqual(TEXT("radius from mesh"), Bounds->SphereRadius, Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("center from mesh"), Bounds->Origin, Sphere->GetBounds().Origin);
		Visual->PrimaryMesh.Reset();
		TestFalse(TEXT("cleared mesh discards prior bounds"), Visual->LoadMeshBounds().IsSet());
	});

	It("applies visual mesh and material before computing physical radius", [this]()
	{
		if (!Sphere) return;
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(
			UMaterial::GetDefaultMaterial(MD_Surface), Visual);
		Visual->PrimaryMesh = Sphere;
		Visual->Materials.Add(Material);
		const FTransform Transform(FRotator(10, 20, 30), FVector(600, -300, 900));
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Transform);
		Planet->VisualDefinition = Visual;
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.CollisionScale = 1.5f;
		Planet->InitializeFromSystem(Params);
		TestEqual(TEXT("radius applied during initialization"), Planet->GetCollisionRadiusCm(),
			3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		Planet->FinishSpawning(Transform);
		UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		USphereComponent* Collision = Planet->FindComponentByClass<USphereComponent>();
		TestEqual(TEXT("mesh comes from visual"), Mesh->GetStaticMesh().Get(), Sphere);
		TestTrue(TEXT("slot zero comes from visual"), Mesh->GetMaterial(0) == Material);
		TestEqual(TEXT("body radius"), Planet->GetBodyRadiusCm(),
			2.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		TestEqual(TEXT("physical collision radius"), Collision->GetScaledSphereRadius(),
			3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		TestTrue(TEXT("bounds centered"), Mesh->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
	});

	It("reapplies changed visuals and clears obsolete material slots on reconstruction", [this]()
	{
		if (!Sphere) return;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube fixture"), Cube)) return;
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(
			UMaterial::GetDefaultMaterial(MD_Surface), Visual);
		Visual->PrimaryMesh = Sphere;
		Visual->Materials.Add(Material);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		Planet->VisualDefinition = Visual;
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.CollisionScale = 1.5f;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		Visual->PrimaryMesh = Cube;
		Visual->Materials.Reset();
		Planet->RerunConstructionScripts();
		UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		TestEqual(TEXT("replacement mesh"), Mesh->GetStaticMesh().Get(), Cube);
		TestTrue(TEXT("old material override removed"), Mesh->GetMaterial(0) == Cube->GetMaterial(0));
		TestEqual(TEXT("new bounds read directly"), Visual->LoadMeshBounds()->SphereRadius, Cube->GetBounds().SphereRadius);
		TestEqual(TEXT("updated physical radius"), Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(),
			3.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		Visual->PrimaryMesh.Reset();
		Planet->RerunConstructionScripts();
		TestNull(TEXT("missing visual mesh clears previous mesh"), Mesh->GetStaticMesh());
		TestEqual(TEXT("no stale radius"), Planet->GetCollisionRadiusCm(), 0.f);
	});

	It("reads an unscaled class radius without creating an actor", [this]()
	{
		if (!Sphere) return;
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TGuardValue<float> ScaleScope(Defaults->Scale, 9.f);
		Visual->PrimaryMesh = Sphere;
		const int32 ActorCount = World->GetCurrentLevel()->Actors.Num();
		const TOptional<float> Radius = APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass());
		if (TestTrue(TEXT("class radius available"), Radius.IsSet()))
		{
			TestEqual(TEXT("base radius excludes actor scale"), Radius.GetValue(),
				static_cast<float>(Sphere->GetBounds().SphereRadius));
		}
		TestEqual(TEXT("actor count unchanged"), World->GetCurrentLevel()->Actors.Num(), ActorCount);
		Visual->PrimaryMesh.Reset();
		TestFalse(TEXT("class with missing visual mesh is unverifiable"),
			APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass()).IsSet());
	});

	It("leaves classes without a visual definition unverifiable", [this]()
	{
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, nullptr);
		TestFalse(TEXT("no visual definition"), APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass()).IsSet());
		TestFalse(TEXT("no class"), APlanet::GetBaseRadiusCmFromClass(nullptr).IsSet());
	});
}

#endif
