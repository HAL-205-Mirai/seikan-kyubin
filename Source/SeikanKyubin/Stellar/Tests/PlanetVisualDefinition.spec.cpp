#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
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

	FPlanetVisual& AddVisual(UPlanetVisualDefinition& Definition, TArray<FPlanetVisualLayer> Layers)
	{
		FPlanetVisual& Visual = Definition.Visuals.AddDefaulted_GetRef();
		Visual.Layers = MoveTemp(Layers);
		Definition.AssignMissingIds();
		return Definition.Visuals.Last();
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
			if (Component->GetStaticMesh() == Mesh && !Component->bReverseCulling)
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
	APlanet* SpawnPlanet(FName VisualId, float Scale, float CollisionScale, const FTransform& Transform = FTransform::Identity);
	UMaterialInstance* MakeMaterial();
	UMaterialInstance* MakeConstantMaterial();
END_DEFINE_SPEC(FPlanetVisualDefinitionSpec)

APlanet* FPlanetVisualDefinitionSpec::SpawnPlanet(FName VisualId, float Scale, float CollisionScale, const FTransform& Transform)
{
	APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Transform);
	Planet->VisualDefinition = Visual;
	Planet->VisualId = VisualId;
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

UMaterialInstance* FPlanetVisualDefinitionSpec::MakeConstantMaterial()
{
	UMaterialInstanceConstant* Material = NewObject<UMaterialInstanceConstant>(Visual);
	Material->SetParentEditorOnly(UMaterial::GetDefaultMaterial(MD_Surface));
	return Material;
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

	It("assigns stable visual ids and lists them with their display names", [this]()
	{
		Visual->Visuals.AddDefaulted(2);
		Visual->Visuals[1].DisplayName = TEXT("Blue");
		Visual->AssignMissingIds();
		TestEqual(TEXT("first id"), Visual->Visuals[0].VisualId, FName(TEXT("visual-0")));
		TestEqual(TEXT("second id"), Visual->Visuals[1].VisualId, FName(TEXT("visual-1")));
		const TArray<FPropertyTextFName> Options = Visual->GetVisualIdOptions();
		if (!TestEqual(TEXT("one option per visual"), Options.Num(), 2)) return;
		TestEqual(TEXT("option value"), Options[1].ValueString, FName(TEXT("visual-1")));
		TestEqual(TEXT("option label"), Options[1].DisplayName.ToString(), FString(TEXT("visual-1 (Blue)")));
		TestEqual(TEXT("unnamed label"), Options[0].DisplayName.ToString(), FString(TEXT("visual-0")));
		Visual->Visuals.RemoveAt(0);
		Visual->Visuals.AddDefaulted();
		Visual->AssignMissingIds();
		TestEqual(TEXT("existing id kept"), Visual->Visuals[0].VisualId, FName(TEXT("visual-1")));
		TestEqual(TEXT("gap reused"), Visual->Visuals[1].VisualId, FName(TEXT("visual-0")));
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TestEqual(TEXT("planet dropdown reads its definition"), Defaults->GetVisualIdOptions().Num(), 2);
	});

	It("loads the body radius from the selected visual's primary layer only", [this]()
	{
		if (!Sphere) return;
		const float Radius = static_cast<float>(Sphere->GetBounds().SphereRadius);
		FPlanetVisual& Planet = AddVisual(*Visual, {MakeLayer(Sphere, nullptr, 2.f), MakeLayer(Sphere, nullptr, 5.f)});
		Planet.Layers[0].GlowShells.AddDefaulted_GetRef().Extent = 4.f;
		AddVisual(*Visual, {MakeLayer(Sphere, nullptr, 3.f)});
		TestEqual(TEXT("primary layer only"), Visual->LoadBodyRadiusCm(TEXT("visual-0")).Get(0.f), 2.f * Radius);
		TestEqual(TEXT("selected visual"), Visual->LoadBodyRadiusCm(TEXT("visual-1")).Get(0.f), 3.f * Radius);
		TestFalse(TEXT("unknown visual"), Visual->LoadBodyRadiusCm(TEXT("visual-9")).IsSet());
		Visual->Visuals[0].Layers[0].bEnabled = false;
		TestFalse(TEXT("disabled primary has no radius"), Visual->LoadBodyRadiusCm(TEXT("visual-0")).IsSet());
	});

	It("applies only the selected visual, each layer as its own mesh and material", [this]()
	{
		if (!Sphere || !Cube) return;
		UMaterialInstance* SphereMaterial = MakeMaterial();
		UMaterialInstance* CubeMaterial = MakeMaterial();
		FPlanetVisual& Layered = AddVisual(*Visual, {MakeLayer(Sphere, SphereMaterial), MakeLayer(Cube, CubeMaterial, 2.f)});
		Layered.Layers.Add_GetRef(MakeLayer(Cube)).bEnabled = false;
		AddVisual(*Visual, {MakeLayer(Cube)});
		const FTransform Transform(FRotator(10, 20, 30), FVector(600, -300, 900));
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f, Transform);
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
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("larger layer does not enlarge the body"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("physical collision radius"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		APlanet* Other = SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f);
		TestEqual(TEXT("other visual has its own layers"), MeshComponents(*Other).Num(), 1);
		const UStaticMeshComponent* OtherPrimary = FindMeshWith(*Other, Cube);
		TestTrue(TEXT("other visual draws its cube as the primary mesh"),
			OtherPrimary && OtherPrimary->GetFName() == TEXT("PrimaryMesh"));
	});

	It("draws each layer's enabled glow shells from that layer, outside the body radius and collision", [this]()
	{
		if (!Sphere || !Cube) return;
		FPlanetVisual& Planet = AddVisual(*Visual, {MakeLayer(Cube), MakeLayer(Sphere, nullptr, 2.f)});
		Planet.Layers[1].GlowShells.AddDefaulted_GetRef().Extent = 3.f;
		Planet.Layers[1].GlowShells.AddDefaulted_GetRef().bEnabled = false;
		Visual->GlowMaterial = MakeConstantMaterial();
		APlanet* Actor = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		const float BodyRadius = 2.f * static_cast<float>(Cube->GetBounds().SphereRadius);
		const float SphereLayerRadius = 2.f * 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius excludes other layers and glow"), Actor->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("collision excludes glow"),
			Actor->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		const TArray<UStaticMeshComponent*> Meshes = MeshComponents(*Actor);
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
		TestEqual(TEXT("glow has no collision"), Glow->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const UMaterialInstanceDynamic* GlowMaterial = Cast<UMaterialInstanceDynamic>(Glow->GetMaterial(0));
		TestTrue(TEXT("glow material instance of the definition"),
			GlowMaterial && GlowMaterial->Parent == Visual->GlowMaterial.Get());
	});

	It("removes obsolete layers, glow and material overrides on reconstruction", [this]()
	{
		if (!Sphere || !Cube) return;
		FPlanetVisual& Planet = AddVisual(*Visual, {MakeLayer(Sphere, MakeMaterial()), MakeLayer(Sphere, nullptr, 2.f)});
		Planet.Layers[0].GlowShells.AddDefaulted();
		Visual->GlowMaterial = MakeConstantMaterial();
		APlanet* Actor = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		const TArray<UStaticMeshComponent*> Before = MeshComponents(*Actor);
		TestEqual(TEXT("two layers and one glow"), Before.Num(), 3);
		Visual->Visuals[0].Layers = {MakeLayer(Cube)};
		Actor->RerunConstructionScripts();
		const TArray<UStaticMeshComponent*> After = MeshComponents(*Actor);
		if (!TestEqual(TEXT("only the primary mesh remains"), After.Num(), 1)) return;
		for (UStaticMeshComponent* Old : Before)
		{
			TestTrue(TEXT("obsolete component destroyed"), Old == After[0] || !IsValid(Old));
		}
		TestEqual(TEXT("replacement mesh"), After[0]->GetStaticMesh().Get(), Cube);
		TestTrue(TEXT("old material override removed"), After[0]->GetMaterial(0) == Cube->GetMaterial(0));
		TestEqual(TEXT("updated physical radius"), Actor->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(),
			3.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		Actor->VisualId = TEXT("visual-9");
		Actor->RerunConstructionScripts();
		TestNull(TEXT("missing visual clears previous mesh"), After[0]->GetStaticMesh().Get());
		TestEqual(TEXT("no stale radius"), Actor->GetCollisionRadiusCm(), 0.f);
	});

	It("reads the selected visual's unscaled class radius without creating an actor", [this]()
	{
		if (!Sphere) return;
		AddVisual(*Visual, {MakeLayer(Sphere)});
		AddVisual(*Visual, {MakeLayer(Sphere, nullptr, 3.f)});
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TGuardValue<FName> VisualIdScope(Defaults->VisualId, TEXT("visual-1"));
		TGuardValue<float> ScaleScope(Defaults->Scale, 9.f);
		const int32 ActorCount = World->GetCurrentLevel()->Actors.Num();
		const TOptional<float> Radius = APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass());
		if (TestTrue(TEXT("class radius available"), Radius.IsSet()))
		{
			TestEqual(TEXT("selected visual, actor scale excluded"), Radius.GetValue(),
				3.f * static_cast<float>(Sphere->GetBounds().SphereRadius));
		}
		TestEqual(TEXT("actor count unchanged"), World->GetCurrentLevel()->Actors.Num(), ActorCount);
		Defaults->VisualId = TEXT("visual-9");
		TestFalse(TEXT("class with an unknown visual is unverifiable"),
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
