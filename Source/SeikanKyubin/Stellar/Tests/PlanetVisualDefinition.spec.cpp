#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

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
	FPlanetVisual& AddVisual(UPlanetVisualDefinition& Definition, UStaticMesh* Mesh, UMaterialInstance* Material = nullptr)
	{
		FPlanetVisual& Visual = Definition.Visuals.AddDefaulted_GetRef();
		Visual.Mesh = Mesh;
		Visual.Material = Material;
		Definition.AssignMissingIds();
		return Definition.Visuals.Last();
	}

	TArray<UStaticMeshComponent*> MeshComponents(const APlanet& Planet)
	{
		TArray<UStaticMeshComponent*> Components;
		Planet.GetComponents(Components);
		Components.Remove(Planet.ImpulseShell);
		Components.Remove(Planet.GetAtmosphereShell());
		Components.Remove(Planet.GetRing());
		Components.Remove(Planet.GetShield());
		for (UStaticMeshComponent* Line : Planet.GetOrbitLines())
		{
			Components.Remove(Line);
		}
		return Components;
	}

	UStaticMeshComponent* FindGlow(const APlanet& Planet)
	{
		for (UStaticMeshComponent* Component : MeshComponents(Planet))
		{
			if (Component->bReverseCulling)
			{
				return Component;
			}
		}
		return nullptr;
	}
}

BEGIN_DEFINE_SPEC(FPlanetVisualDefinitionSpec, "SKKB.Stellar.VisualDefinition",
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

	It("loads the body radius from the selected visual's mesh, never from its glow", [this]()
	{
		if (!Sphere || !Cube) return;
		AddVisual(*Visual, Sphere).Glow.Extent = 4.f;
		AddVisual(*Visual, Cube);
		TestEqual(TEXT("mesh radius"), Visual->LoadBodyRadiusCm(TEXT("visual-0")).Get(0.f),
			static_cast<float>(Sphere->GetBounds().SphereRadius));
		TestEqual(TEXT("selected visual"), Visual->LoadBodyRadiusCm(TEXT("visual-1")).Get(0.f),
			static_cast<float>(Cube->GetBounds().SphereRadius));
		TestFalse(TEXT("unknown visual"), Visual->LoadBodyRadiusCm(TEXT("visual-9")).IsSet());
		Visual->Visuals[0].Mesh.Reset();
		TestFalse(TEXT("visual without mesh has no radius"), Visual->LoadBodyRadiusCm(TEXT("visual-0")).IsSet());
	});

	It("applies only the selected visual's mesh and material to the primary mesh", [this]()
	{
		if (!Sphere || !Cube) return;
		UMaterialInstance* SphereMaterial = MakeMaterial();
		AddVisual(*Visual, Sphere, SphereMaterial);
		AddVisual(*Visual, Cube);
		const FTransform Transform(FRotator(10, 20, 30), FVector(600, -300, 900));
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f, Transform);
		const TArray<UStaticMeshComponent*> Meshes = MeshComponents(*Planet);
		if (!TestEqual(TEXT("primary mesh only without a glow material"), Meshes.Num(), 1)) return;
		TestEqual(TEXT("primary mesh"), Meshes[0]->GetFName(), FName(TEXT("PrimaryMesh")));
		TestEqual(TEXT("visual mesh"), Meshes[0]->GetStaticMesh().Get(), Sphere);
		TestTrue(TEXT("visual material"), Meshes[0]->GetMaterial(0) == SphereMaterial);
		TestTrue(TEXT("mesh bounds centered"), Meshes[0]->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("physical collision radius"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		APlanet* Other = SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f);
		TestEqual(TEXT("other visual mesh"), MeshComponents(*Other)[0]->GetStaticMesh().Get(), Cube);
	});

	It("draws an enabled glow from the body mesh, outside the body radius and collision", [this]()
	{
		if (!Sphere) return;
		AddVisual(*Visual, Sphere).Glow.Extent = 3.f;
		AddVisual(*Visual, Sphere).Glow.bEnabled = false;
		Visual->GlowMaterial = MakeConstantMaterial();
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius excludes glow"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("collision excludes glow"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		TestEqual(TEXT("body and glow"), MeshComponents(*Planet).Num(), 2);
		UStaticMeshComponent* Glow = FindGlow(*Planet);
		if (!TestNotNull(TEXT("glow"), Glow)) return;
		TestEqual(TEXT("glow uses the body mesh"), Glow->GetStaticMesh().Get(), Sphere);
		TestEqual(TEXT("glow extent over body radius"), static_cast<float>(Glow->Bounds.SphereRadius), 3.f * BodyRadius, 0.01f);
		TestFalse(TEXT("glow casts no shadow"), Glow->CastShadow);
		TestEqual(TEXT("glow has no collision"), Glow->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const UMaterialInstanceDynamic* GlowMaterial = Cast<UMaterialInstanceDynamic>(Glow->GetMaterial(0));
		TestTrue(TEXT("glow material instance of the definition"),
			GlowMaterial && GlowMaterial->Parent == Visual->GlowMaterial.Get());
		TestNull(TEXT("disabled glow draws nothing"), FindGlow(*SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f)));
	});

	It("draws an atmosphere shell with the visual's own material and the body radius, apart from the glow", [this]()
	{
		if (!Sphere) return;
		FPlanetVisual& WithAtmosphere = AddVisual(*Visual, Sphere);
		UMaterialInstance* AtmosphereMaterial = MakeConstantMaterial();
		WithAtmosphere.Atmosphere.Material = AtmosphereMaterial;
		WithAtmosphere.Atmosphere.ShellExtent = 1.5f;
		AddVisual(*Visual, Sphere);
		Visual->GlowMaterial = MakeConstantMaterial();
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius excludes atmosphere"), Planet->GetBodyRadiusCm(), BodyRadius);
		TestEqual(TEXT("collision excludes atmosphere"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.5f * BodyRadius);
		TestNotNull(TEXT("glow still drawn"), FindGlow(*Planet));
		UStaticMeshComponent* Shell = Planet->GetAtmosphereShell();
		if (!TestNotNull(TEXT("atmosphere shell"), Shell)) return;
		TestEqual(TEXT("shell uses the body mesh"), Shell->GetStaticMesh().Get(), Sphere);
		TestEqual(TEXT("shell extent over body radius"), static_cast<float>(Shell->Bounds.SphereRadius), 1.5f * BodyRadius, 0.01f);
		TestTrue(TEXT("shell centred on the planet"), Shell->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		TestTrue(TEXT("shell uses the visual's material as it is"), Shell->GetMaterial(0) == AtmosphereMaterial);
		TestEqual(TEXT("shell is not spun"), Shell->GetAttachParent(), Planet->GetRootComponent());
		TestTrue(TEXT("shell stays visible from inside"), Shell->bReverseCulling);
		TestFalse(TEXT("shell casts no shadow"), Shell->CastShadow);
		TestEqual(TEXT("shell has no collision"), Shell->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const TArray<float>& Data = Shell->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("body radius given to the material"), Data.Num() >= 1))
		{
			TestEqual(TEXT("body radius in world units"), Data[0], BodyRadius);
		}
		TestNull(TEXT("no material draws no atmosphere"), SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f)->GetAtmosphereShell());
		Visual->Visuals[0].Atmosphere.Material.Reset();
		Planet->RerunConstructionScripts();
		TestFalse(TEXT("old shell destroyed"), IsValid(Shell));
		TestNull(TEXT("atmosphere removed on reconstruction"), Planet->GetAtmosphereShell());
	});

	It("draws a ring across the spin axis with the visual's own material and gives both materials its radii", [this]()
	{
		if (!Sphere) return;
		FPlanetVisual& WithRing = AddVisual(*Visual, Sphere);
		UMaterialInstance* RingMaterial = MakeConstantMaterial();
		WithRing.Ring.Material = RingMaterial;
		WithRing.Ring.InnerRadius = 1.5f;
		WithRing.Ring.OuterRadius = 2.5f;
		WithRing.Ring.Thickness = 0.2f;
		AddVisual(*Visual, Sphere);
		const FVector TiltedAxis = FVector(1., 0., 1.).GetSafeNormal();
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		Planet->VisualDefinition = Visual;
		Planet->VisualId = TEXT("visual-0");
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.SpinAxis = TiltedAxis;
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius excludes the ring"), Planet->GetBodyRadiusCm(), BodyRadius);
		UStaticMeshComponent* Ring = Planet->GetRing();
		if (!TestNotNull(TEXT("ring"), Ring)) return;
		TestTrue(TEXT("ring uses the visual's material as it is"), Ring->GetMaterial(0) == RingMaterial);
		TestEqual(TEXT("ring is not spun"), Ring->GetAttachParent(), Planet->GetRootComponent());
		TestTrue(TEXT("ring lies across the spin axis"), Ring->GetUpVector().Equals(TiltedAxis, 0.001));
		TestTrue(TEXT("ring centred on the planet"), Ring->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		const FVector RingExtent = Ring->GetStaticMesh()->GetBounds().BoxExtent * Ring->GetRelativeScale3D();
		TestEqual(TEXT("ring volume reaches the outer radius"),
			static_cast<float>(RingExtent.X), 2.5f * BodyRadius, 0.01f * BodyRadius);
		TestEqual(TEXT("ring volume is as thick as the ring"),
			static_cast<float>(RingExtent.Z), 0.1f * BodyRadius, 0.001f * BodyRadius);
		TestTrue(TEXT("ring stays on screen with the camera inside it"), Ring->bReverseCulling);
		TestFalse(TEXT("ring casts no shadow"), Ring->CastShadow);
		TestEqual(TEXT("ring has no collision"), Ring->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const TArray<float>& RingData = Ring->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("shape given to the ring material"), RingData.Num() >= 15))
		{
			TestEqual(TEXT("body radius in world units"), RingData[0], BodyRadius);
			TestEqual(TEXT("ring inner radius"), RingData[12], 1.5f);
			TestEqual(TEXT("ring outer radius"), RingData[13], 2.5f);
			TestEqual(TEXT("ring thickness"), RingData[14], 0.2f);
		}
		const UStaticMeshComponent* Surface = MeshComponents(*Planet)[0];
		const TArray<float>& SurfaceData = Surface->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("radii given to the surface material for the ring shadow"), SurfaceData.Num() >= 14))
		{
			TestEqual(TEXT("surface inner radius"), SurfaceData[12], 1.5f);
			TestEqual(TEXT("surface outer radius"), SurfaceData[13], 2.5f);
		}
		TestNull(TEXT("no material draws no ring"), SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f)->GetRing());
		Visual->Visuals[0].Ring.Material.Reset();
		Planet->RerunConstructionScripts();
		TestFalse(TEXT("old ring destroyed"), IsValid(Ring));
		TestNull(TEXT("ring removed on reconstruction"), Planet->GetRing());
		const TArray<float>& ClearedData = Surface->GetCustomPrimitiveData().Data;
		TestTrue(TEXT("ring shadow removed with the ring"), ClearedData.Num() < 14 || ClearedData[13] == 0.f);
	});

	It("draws no ring and no ring shadow when the outer radius is not past the inner radius", [this]()
	{
		if (!Sphere) return;
		FPlanetVisual& WithRing = AddVisual(*Visual, Sphere);
		WithRing.Ring.Material = MakeConstantMaterial();
		WithRing.Ring.InnerRadius = 2.f;
		WithRing.Ring.OuterRadius = 2.f;
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		TestNull(TEXT("no ring"), Planet->GetRing());
		const TArray<float>& SurfaceData = MeshComponents(*Planet)[0]->GetCustomPrimitiveData().Data;
		TestTrue(TEXT("no ring shadow"), SurfaceData.Num() < 14 || SurfaceData[13] == 0.f);
	});

	It("draws each orbit line with a material in its own tilted plane around the spin axis, not spun", [this]()
	{
		if (!Sphere) return;
		FPlanetVisual& WithLines = AddVisual(*Visual, Sphere);
		UMaterialInstance* FirstMaterial = MakeConstantMaterial();
		UMaterialInstance* SecondMaterial = MakeConstantMaterial();
		FPlanetOrbitLine& Flat = WithLines.OrbitLines.AddDefaulted_GetRef();
		Flat.Material = FirstMaterial;
		Flat.Radius = 1.5f;
		WithLines.OrbitLines.AddDefaulted();
		FPlanetOrbitLine& Tilted = WithLines.OrbitLines.AddDefaulted_GetRef();
		Tilted.Material = SecondMaterial;
		Tilted.Radius = 2.f;
		Tilted.InclinationDeg = 30.f;
		Tilted.YawDeg = 90.f;
		AddVisual(*Visual, Sphere);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		Planet->VisualDefinition = Visual;
		Planet->VisualId = TEXT("visual-0");
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.SpinAxis = FVector(1., 0., 0.);
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("body radius excludes the lines"), Planet->GetBodyRadiusCm(), BodyRadius);
		const TArray<UStaticMeshComponent*> Lines = Planet->GetOrbitLines();
		if (!TestEqual(TEXT("a line without a material is not drawn"), Lines.Num(), 2)) return;
		TestTrue(TEXT("first line material as it is"), Lines[0]->GetMaterial(0) == FirstMaterial);
		TestTrue(TEXT("second line material as it is"), Lines[1]->GetMaterial(0) == SecondMaterial);
		TestEqual(TEXT("line is not spun"), Lines[0]->GetAttachParent(), Planet->GetRootComponent());
		TestTrue(TEXT("flat line lies across the spin axis"), Lines[0]->GetUpVector().Equals(FVector(1., 0., 0.), 0.001));
		const double TiltFromAxisDeg = FMath::RadiansToDegrees(FMath::Acos(Lines[1]->GetUpVector() | FVector(1., 0., 0.)));
		TestEqual(TEXT("tilted line leans by its inclination"), TiltFromAxisDeg, 30., 0.01);
		TestFalse(TEXT("yaw turns the tilt around the axis"), Lines[1]->GetUpVector().Equals(
			FQuat::FindBetweenNormals(FVector::UpVector, FVector(1., 0., 0.)).RotateVector(
				FQuat(FVector::ForwardVector, FMath::DegreesToRadians(30.)).RotateVector(FVector::UpVector)), 0.001));
		TestTrue(TEXT("line centred on the planet"), Lines[1]->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		const FVector LineExtent = Lines[1]->GetStaticMesh()->GetBounds().BoxExtent * Lines[1]->GetRelativeScale3D();
		TestTrue(TEXT("carrier reaches past the line radius"), LineExtent.X > 2.f * BodyRadius);
		TestTrue(TEXT("carrier is flat"), LineExtent.Z < 0.1f * BodyRadius);
		TestFalse(TEXT("line casts no shadow"), Lines[0]->CastShadow);
		TestEqual(TEXT("line has no collision"), Lines[0]->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const TArray<float>& LineData = Lines[1]->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("shape given to the line material"), LineData.Num() >= 3))
		{
			TestEqual(TEXT("body radius in world units"), LineData[0], BodyRadius);
			TestEqual(TEXT("line radius over the body radius"), LineData[1], 2.f);
			TestEqual(TEXT("carrier half thickness over the body radius"),
				LineData[2] * BodyRadius, static_cast<float>(LineExtent.Z), 0.001f * BodyRadius);
		}
		TestEqual(TEXT("no lines without the field"), SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f)->GetOrbitLines().Num(), 0);
		UStaticMeshComponent* OldLine = Lines[0];
		Visual->Visuals[0].OrbitLines.Reset();
		Planet->RerunConstructionScripts();
		TestFalse(TEXT("old line destroyed"), IsValid(OldLine));
		TestEqual(TEXT("lines removed on reconstruction"), Planet->GetOrbitLines().Num(), 0);
	});

	It("draws a shield shell from the body mesh with its own material and the pole axis", [this]()
	{
		if (!Sphere) return;
		FPlanetVisual& WithShield = AddVisual(*Visual, Sphere);
		UMaterialInstance* ShieldMaterial = MakeConstantMaterial();
		WithShield.Shield.Material = ShieldMaterial;
		WithShield.Shield.Radius = 1.5f;
		AddVisual(*Visual, Sphere);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
		Planet->VisualDefinition = Visual;
		Planet->VisualId = TEXT("visual-0");
		FPlanetSpawnParams Params;
		Params.Scale = 2.f;
		Params.CollisionScale = 1.2f;
		Params.SpinAxis = FVector(0., 2., 0.);
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(FTransform::Identity);
		const float BodyRadius = 2.f * static_cast<float>(Sphere->GetBounds().SphereRadius);
		TestEqual(TEXT("collision excludes the shield"),
			Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(), 1.2f * BodyRadius);
		UStaticMeshComponent* Shield = Planet->GetShield();
		if (!TestNotNull(TEXT("shield"), Shield)) return;
		TestEqual(TEXT("shield uses the body mesh"), Shield->GetStaticMesh().Get(), Sphere);
		TestTrue(TEXT("shield uses the visual's material as it is"), Shield->GetMaterial(0) == ShieldMaterial);
		TestEqual(TEXT("shield extent over body radius"), static_cast<float>(Shield->Bounds.SphereRadius), 1.5f * BodyRadius, 0.01f);
		TestTrue(TEXT("shield centred on the planet"), Shield->Bounds.Origin.Equals(Planet->GetActorLocation(), 0.01));
		TestEqual(TEXT("shield is not spun"), Shield->GetAttachParent(), Planet->GetRootComponent());
		TestFalse(TEXT("shield casts no shadow"), Shield->CastShadow);
		TestEqual(TEXT("shield has no collision"), Shield->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		const TArray<float>& Data = Shield->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("pole axis given to the shield material"), Data.Num() >= 3))
		{
			TestTrue(TEXT("unit pole axis"), FVector(Data[0], Data[1], Data[2]).Equals(FVector(0., 1., 0.), 0.001));
		}
		TestNull(TEXT("no material draws no shield"), SpawnPlanet(TEXT("visual-1"), 2.f, 1.5f)->GetShield());
		Visual->Visuals[0].Shield.Material.Reset();
		Planet->RerunConstructionScripts();
		TestFalse(TEXT("old shield destroyed"), IsValid(Shield));
		TestNull(TEXT("shield removed on reconstruction"), Planet->GetShield());
	});

	It("removes the obsolete glow and material override on reconstruction", [this]()
	{
		if (!Sphere || !Cube) return;
		AddVisual(*Visual, Sphere, MakeMaterial());
		Visual->GlowMaterial = MakeConstantMaterial();
		APlanet* Planet = SpawnPlanet(TEXT("visual-0"), 2.f, 1.5f);
		UStaticMeshComponent* OldGlow = FindGlow(*Planet);
		TestNotNull(TEXT("glow before"), OldGlow);
		Visual->Visuals[0].Mesh = Cube;
		Visual->Visuals[0].Material.Reset();
		Visual->Visuals[0].Glow.bEnabled = false;
		Planet->RerunConstructionScripts();
		const TArray<UStaticMeshComponent*> After = MeshComponents(*Planet);
		if (!TestEqual(TEXT("only the primary mesh remains"), After.Num(), 1)) return;
		TestFalse(TEXT("old glow destroyed"), IsValid(OldGlow));
		TestEqual(TEXT("replacement mesh"), After[0]->GetStaticMesh().Get(), Cube);
		TestTrue(TEXT("old material override removed"), After[0]->GetMaterial(0) == Cube->GetMaterial(0));
		TestEqual(TEXT("updated physical radius"), Planet->FindComponentByClass<USphereComponent>()->GetScaledSphereRadius(),
			3.f * static_cast<float>(Cube->GetBounds().SphereRadius));
		Planet->VisualId = TEXT("visual-9");
		Planet->RerunConstructionScripts();
		TestNull(TEXT("missing visual clears previous mesh"), After[0]->GetStaticMesh().Get());
		TestEqual(TEXT("no stale radius"), Planet->GetCollisionRadiusCm(), 0.f);
	});

	It("reads the selected visual's unscaled class radius without creating an actor", [this]()
	{
		if (!Sphere || !Cube) return;
		AddVisual(*Visual, Sphere);
		AddVisual(*Visual, Cube);
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TGuardValue<FName> VisualIdScope(Defaults->VisualId, TEXT("visual-1"));
		TGuardValue<float> ScaleScope(Defaults->Scale, 9.f);
		const int32 ActorCount = World->GetCurrentLevel()->Actors.Num();
		const TOptional<float> Radius = APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass());
		if (TestTrue(TEXT("class radius available"), Radius.IsSet()))
		{
			TestEqual(TEXT("selected visual, actor scale excluded"), Radius.GetValue(),
				static_cast<float>(Cube->GetBounds().SphereRadius));
		}
		TestEqual(TEXT("actor count unchanged"), World->GetCurrentLevel()->Actors.Num(), ActorCount);
		Defaults->VisualId = TEXT("visual-9");
		TestFalse(TEXT("class with an unknown visual is unverifiable"),
			APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass()).IsSet());
	});

	It("takes the class radius from a given VisualId instead of the class's own", [this]()
	{
		if (!Sphere || !Cube) return;
		AddVisual(*Visual, Sphere);
		AddVisual(*Visual, Cube);
		APlanet* Defaults = GetMutableDefault<APlanet>();
		TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(Defaults->VisualDefinition, Visual);
		TGuardValue<FName> VisualIdScope(Defaults->VisualId, TEXT("visual-0"));
		TestEqual(TEXT("given visual"), APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass(), TEXT("visual-1")).Get(0.f),
			static_cast<float>(Cube->GetBounds().SphereRadius));
		TestEqual(TEXT("None keeps the class visual"), APlanet::GetBaseRadiusCmFromClass(APlanet::StaticClass(), NAME_None).Get(0.f),
			static_cast<float>(Sphere->GetBounds().SphereRadius));
	});

	It("applies the system's VisualId over the planet's own, and keeps its own for None", [this]()
	{
		if (!Sphere || !Cube) return;
		AddVisual(*Visual, Sphere);
		AddVisual(*Visual, Cube);
		const auto SpawnWithSystemVisual = [this](FName SystemVisualId)
		{
			APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), FTransform::Identity);
			Planet->VisualDefinition = Visual;
			Planet->VisualId = TEXT("visual-0");
			FPlanetSpawnParams Params;
			Params.VisualId = SystemVisualId;
			Planet->InitializeFromSystem(Params);
			Planet->FinishSpawning(FTransform::Identity);
			return Planet;
		};
		TestEqual(TEXT("system visual"), MeshComponents(*SpawnWithSystemVisual(TEXT("visual-1")))[0]->GetStaticMesh().Get(), Cube);
		TestEqual(TEXT("own visual"), MeshComponents(*SpawnWithSystemVisual(NAME_None))[0]->GetStaticMesh().Get(), Sphere);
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
