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

namespace PlanetVisualDefinitionTest
{
	FPlanetVisualLayer MakeLayer(UStaticMesh* Mesh, UMaterialInstance* Material = nullptr, float Scale = 1.f)
	{
		FPlanetVisualLayer Layer;
		Layer.Mesh = Mesh;
		Layer.Material = Material;
		Layer.Scale = Scale;
		return Layer;
	}

	TArray<UStaticMeshComponent*> MeshComponents(const APlanet& Planet)
	{
		TArray<UStaticMeshComponent*> Components;
		Planet.GetComponents(Components);
		return Components;
	}

	UStaticMeshComponent* FindMeshWith(const APlanet& Planet, const UStaticMesh* Mesh)
	{
		for (UStaticMeshComponent* Component : MeshComponents(Planet))
		{
			if (Component->GetStaticMesh() == Mesh)
			{
				return Component;
			}
		}
		return nullptr;
	}
}

BEGIN_DEFINE_SPEC(FPlanetVisualDefinitionSpec, "SeikanKyubin.Stellar.VisualDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStaticMesh* Sphere = nullptr;
	UStaticMesh* Cube = nullptr;
	UPlanetVisualDefinition* Visual = nullptr;
	APlanet* SpawnPlanet(float Scale, float CollisionScale, const FTransform& Transform = FTransform::Identity);
	UMaterialInstance* MakeMaterial();
END_DEFINE_SPEC(FPlanetVisualDefinitionSpec)

APlanet* FPlanetVisualDefinitionSpec::SpawnPlanet(float Scale, float CollisionScale, const FTransform& Transform)
{
	APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Transform);
	Planet->VisualDefinition = Visual;
	FPlanetSpawnParams Params;
	Params.Scale = Scale;
	Params.CollisionScale = CollisionScale;
	Planet->InitializeFromSystem(Params);
	Planet->FinishSpawning(Transform);
	return Planet;
}

UMaterialInstance* FPlanetVisualDefinitionSpec::MakeMaterial()
{
	return UMaterialInstanceDynamic::Create(UMaterial::GetDefaultMaterial(MD_Surface), Visual);
}

void FPlanetVisualDefinitionSpec::Define()
{
	using namespace PlanetVisualDefinitionTest;

	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		TestNotNull(TEXT("engine cube fixture"), Cube);
		Visual = NewObject<UPlanetVisualDefinition>();
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Sphere = nullptr;
		Cube = nullptr;
		Visual = nullptr;
	});

	It("loads the body radius from the largest enabled layer without a cache", [this]()
	{
		if (!Sphere) return;
		const float Radius = static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestFalse(TEXT("no layer has no radius"), Visual->LoadBodyRadiusCm().IsSet());
		Visual->Layers.Add(MakeLayer(Sphere));
		Visual->Layers.Add(MakeLayer(Sphere, nullptr, 2.f));
		TestEqual(TEXT("largest scaled layer"), Visual->LoadBodyRadiusCm().Get(0.f), 2.f * Radius);
		Visual->Layers[1].bEnabled = false;
		TestEqual(TEXT("disabled layer ignored"), Visual->LoadBodyRadiusCm().Get(0.f), Radius);
		Visual->Layers[0].GlowShells.AddDefaulted_GetRef().Extent = 5.f;
		TestEqual(TEXT("glow ignored"), Visual->LoadBodyRadiusCm().Get(0.f), Radius);
		Visual->Layers[0].Mesh.Reset();
		TestFalse(TEXT("cleared mesh discards prior radius"), Visual->LoadBodyRadiusCm().IsSet());
	});

	It("applies every enabled layer as its own mesh and material", [this]()
	{
		if (!Sphere || !Cube) return;
		UMaterialInstance* SphereMaterial = MakeMaterial();
		UMaterialInstance* CubeMaterial = MakeMaterial();
		Visual->Layers.Add(MakeLayer(Sphere, SphereMaterial));
		Visual->Layers.Add(MakeLayer(Cube, CubeMaterial, 2.f));
		FPlanetVisualLayer& Disabled = Visual->Layers.Add_GetRef(MakeLayer(Cube));
		Disabled.bEnabled = false;
		const FTransform Transform(FRotator(10, 20, 30), FVector(600, -300, 900));
		APlanet* Planet = SpawnPlanet(2.f, 1.5f, Transform);
		TestEqual(TEXT("one component per enabled layer"), MeshComponents(*Planet).Num(), 2);
		UStaticMeshComponent* SphereMesh = FindMeshWith(*Planet, Sphere);
		UStaticMeshComponent* CubeMesh = FindMeshWith(*Planet, Cube);
		if (!TestNotNull(TEXT("sphere layer"), SphereMesh) || !TestNotNull(TEXT("cube layer"), CubeMesh)) return;
		TestEqual(TEXT("first layer uses the primary mesh"), SphereMesh->GetFName(), FName(TEXT("PrimaryMesh")));
		TestTrue(TEXT("sphere layer material"), SphereMesh->GetMaterial(0) == SphereMaterial);
		TestTrue(TEXT("cube layer material"), CubeMesh->GetMaterial(0) == CubeMaterial);
		TestEqual(TEXT("layer scale on planet scale"), CubeMesh->GetRelativeScale3D(), FVector(4.f));
		TestEqual(TEXT("layer spins with the body"), CubeMesh->GetAttachParent(), SphereMesh->GetAttachParent());
		TestEqual(TEXT("layer has no collision"), CubeMesh->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestTrue(TEXT("layer bounds centered"), CubeMesh->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		const float BodyRadius = 2.f * FMath::Max(static_cast<float>(Sphere->GetBounds().SphereRadius),
			2.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		TestEqual(TEXT("body radius from largest layer"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("physical collision radius"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
	});

	It("draws each layer's enabled glow shells from that layer, outside the body radius and collision", [this]()
	{
		if (!Sphere || !Cube) return;
		Visual->Layers.Add(MakeLayer(Cube));
		FPlanetVisualLayer& GlowingLayer = Visual->Layers.Add_GetRef(MakeLayer(Sphere, nullptr, 2.f));
		GlowingLayer.GlowShells.AddDefaulted_GetRef().Extent = 3.f;
		GlowingLayer.GlowShells.AddDefaulted_GetRef().bEnabled = false;
		Visual->GlowMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		APlanet* Planet = SpawnPlanet(2.f, 1.5f);
		const float SphereLayerRadius = 2.f * 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		const float BodyRadius = FMath::Max(SphereLayerRadius, 2.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		TestEqual(TEXT("body radius excludes glow"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("collision excludes glow"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		const TArray<UStaticMeshComponent*> Meshes = MeshComponents(*Planet);
		if (!TestEqual(TEXT("two layers and the one enabled glow"), Meshes.Num(), 3)) return;
		UStaticMeshComponent* Glow = nullptr;
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			Glow = Mesh->bReverseCulling ? Mesh : Glow;
		}
		if (!TestNotNull(TEXT("glow shell"), Glow)) return;
		TestEqual(TEXT("glow uses its layer mesh"), Glow->GetStaticMesh().Get(), Sphere);
		TestEqual(TEXT("glow extent over its layer radius"), static_cast<float>(Glow->Bounds.SphereRadius),
			3.f * SphereLayerRadius, 0.01f);
		TestFalse(TEXT("glow casts no shadow"), Glow->CastShadow);
		TestTrue(TEXT("glow reverse culled"), Glow->bReverseCulling);
		TestEqual(TEXT("glow has no collision"), Glow->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const UMaterialInstanceDynamic* GlowMaterial = Cast<UMaterialInstanceDynamic>(Glow->GetMaterial(0));
		TestTrue(TEXT("glow material instance of the definition"),
			GlowMaterial && GlowMaterial->Parent == Visual->GlowMaterial.Get());
	});

	It("removes obsolete layers, glow and material overrides on reconstruction", [this]()
	{
		if (!Sphere || !Cube) return;
		Visual->Layers.Add(MakeLayer(Sphere, MakeMaterial()));
		Visual->Layers.Add(MakeLayer(Sphere, nullptr, 2.f));
		Visual->GlowMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		Visual->Layers[0].GlowShells.AddDefaulted();
		APlanet* Planet = SpawnPlanet(2.f, 1.5f);
		const TArray<UStaticMeshComponent*> Before = MeshComponents(*Planet);
		TestEqual(TEXT("two layers and one glow"), Before.Num(), 3);
		Visual->Layers = {MakeLayer(Cube)};
		Planet->RerunConstructionScripts();
		const TArray<UStaticMeshComponent*> After = MeshComponents(*Planet);
		if (!TestEqual(TEXT("only the primary mesh remains"), After.Num(), 1)) return;
		for (UStaticMeshComponent* Old : Before)
		{
			TestTrue(TEXT("obsolete component destroyed"), Old == After[0] || !IsValid(Old));
		}
		TestEqual(TEXT("replacement mesh"), After[0]->GetStaticMesh().Get(), Cube);
		TestTrue(TEXT("old material override removed"), After[0]->GetMaterial(0) == Cube->GetMaterial(0));
		TestEqual(TEXT("updated physical radius"), Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(),
			3.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		Visual->Layers.Reset();
		Planet->RerunConstructionScripts();
		TestNull(TEXT("no layer clears previous mesh"), After[0]->GetStaticMesh().Get());
		TestEqual(TEXT("no stale radius"), Planet->GetCollisionRadiusCm(), 0.f);
	});

	It("reads an unscaled class radius without creating an actor", [this]()
	{
		if (!Sphere) return;
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TGuardValue<float> ScaleScope(Defaults->Scale, 9.f);
		Visual->Layers.Add(MakeLayer(Sphere, nullptr, 3.f));
		const int32 ActorCount = World->GetCurrentLevel()->Actors.Num();
		const TOptional<float> Radius = APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass());
		if (TestTrue(TEXT("class radius available"), Radius.IsSet()))
		{
			TestEqual(TEXT("base radius excludes actor scale"), Radius.GetValue(),
				3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		}
		TestEqual(TEXT("actor count unchanged"), World->GetCurrentLevel()->Actors.Num(), ActorCount);
		Visual->Layers.Reset();
		TestFalse(TEXT("class without layers is unverifiable"),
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
