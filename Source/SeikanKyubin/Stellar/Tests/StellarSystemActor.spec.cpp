#include "Stellar/Tests/StellarBeginPlayProbe.h"

#include "EngineUtils.h"
#include "Stellar/Planet.h"

void AStellarBeginPlayProbe::BeginPlay()
{
	Super::BeginPlay();
	PlanetCountAtBeginPlay = 0;
	for (TActorIterator<APlanet> It(GetWorld()); It; ++It)
	{
		++PlanetCountAtBeginPlay;
	}
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetData.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ProceduralMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarSystemSubsystem.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace StellarSystemActorTest
{
	UStellarSystemDefinition* MakeDefinition()
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>();
		FStarDefinition& Star = Definition->Stars.AddDefaulted_GetRef();
		Star.StarClass = AStar::StaticClass();
		Star.InitialTransform = FTransform(FRotator(10, 20, 30), FVector(400, 500, 600), FVector(9.f));
		Definition->Orbits.AddDefaulted();
		FOrbitDefinition& Orbit = Definition->Orbits.AddDefaulted_GetRef();
		Orbit.Shape = EStellarOrbitShape::Ellipse;
		Orbit.CenterOffset = FVector(800, 500, 1000);
		Orbit.PlaneOrientation = FRotator(60, 20, 10);
		Orbit.SemiMajorAxis = 8000.f;
		Orbit.SemiMinorAxis = 3000.f;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FPlanetDefinition& Planet = Definition->Planets.AddDefaulted_GetRef();
			Planet.PlanetClass = APlanet::StaticClass();
			Planet.InitialPhaseDeg = Index * 45.f;
		}
		Definition->AssignMissingIds();
		Definition->Planets[2].OrbitId = Definition->Orbits[1].OrbitId;
		Definition->TimeScale = 2.f;
		return Definition;
	}

	void NotifyDefinition(UStellarSystemDefinition* Definition, EPropertyChangeType::Type ChangeType = EPropertyChangeType::ValueSet)
	{
		FPropertyChangedEvent Event(FindFProperty<FProperty>(UStellarSystemDefinition::StaticClass(),
			GET_MEMBER_NAME_CHECKED(UStellarSystemDefinition, Orbits)), ChangeType);
		Definition->PostEditChangeProperty(Event);
	}

	AStellarSystemActor* MakeSystem(UWorld* World, UStellarSystemDefinition* Definition,
		const FTransform& Transform = FTransform::Identity)
	{
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Transform);
		System->Definition = Definition;
		System->FinishSpawning(Transform);
		if (World->WorldType == EWorldType::Editor)
		{
			FPropertyChangedEvent Event(FindFProperty<FProperty>(AStellarSystemActor::StaticClass(),
				GET_MEMBER_NAME_CHECKED(AStellarSystemActor, Definition)), EPropertyChangeType::ValueSet);
			static_cast<AActor*>(System)->PostEditChangeProperty(Event);
		}
		return System;
	}

	UWorld* MakeWorld(EWorldType::Type Type)
	{
		const UWorld::InitializationValues Values = UWorld::InitializationValues().CreatePhysicsScene(true)
			.ShouldSimulatePhysics(false).EnableTraceCollision(true).CreateNavigation(false).CreateAISystem(false);
		UWorld* World = UWorld::CreateWorld(Type, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
		GEngine->CreateNewWorldContext(Type).SetCurrentWorld(World);
		return World;
	}

	UWorld* MakeGameWorld()
	{
		UWorld* World = MakeWorld(EWorldType::Game);
		UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
		World->SetGameInstance(GameInstance);
		GEngine->GetWorldContextFromWorldChecked(World).OwningGameInstance = GameInstance;
		World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
		World->SetGameMode(FURL());
		return World;
	}
}

BEGIN_DEFINE_SPEC(FStellarSystemActorSpec, "SKKB.Stellar.SystemActor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	UStellarSystemDefinition* Definition = nullptr;
END_DEFINE_SPEC(FStellarSystemActorSpec)

void FStellarSystemActorSpec::Define()
{
	BeforeEach([this]()
	{
		World = StellarSystemActorTest::MakeWorld(EWorldType::Editor);
		Definition = StellarSystemActorTest::MakeDefinition();
		TestNotNull(TEXT("world subsystem initialized"), World->GetSubsystem<UStellarSystemSubsystem>());
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
		Definition = nullptr;
	});

	It("creates transient owned bodies and registries without dirtying the level", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		World->GetPackage()->SetDirtyFlag(false);
		System->RebuildBodies();
		TestEqual(TEXT("planet registry"), System->GetPlanets().Num(), 3);
		for (FName Id : {FName(TEXT("orbit-0")), FName(TEXT("orbit-1"))})
		{
			TestNotNull(TEXT("orbit registry"), System->FindOrbit(Id));
		}
		AStar* Star = System->FindStar(TEXT("star-0"));
		if (!TestNotNull(TEXT("star registry"), Star)) return;
		TArray<AActor*> Bodies = {Star, System->FindOrbit(TEXT("orbit-0")), System->FindOrbit(TEXT("orbit-1"))};
		for (const auto& Entry : System->GetPlanets()) Bodies.Add(Entry.Value);
		for (AActor* Body : Bodies)
		{
			if (!TestNotNull(TEXT("body"), Body)) continue;
			TestTrue(TEXT("transient flags"), Body->HasAllFlags(RF_Transient | RF_DuplicateTransient | RF_TextExportTransient));
			TestFalse(TEXT("not transactional"), Body->HasAnyFlags(RF_Transactional));
			TestTrue(TEXT("owner"), Body->GetOwner() == System);
			TestTrue(TEXT("same level"), Body->GetLevel() == System->GetLevel());
			TestTrue(TEXT("outliner label"), Body->GetActorLabel().StartsWith(System->GetActorLabel() + TEXT("_")));
		}
		TestTrue(TEXT("star parent"), Star->GetAttachParentActor() == System);
		TestTrue(TEXT("orbit parent"), System->FindOrbit(TEXT("orbit-0"))->GetAttachParentActor() == System);
		TestTrue(TEXT("planet parent"), System->FindPlanet(TEXT("planet-0"))->GetAttachParentActor() == System->FindOrbit(TEXT("orbit-0")));
		TestEqual(TEXT("first orbit members"), System->FindOrbit(TEXT("orbit-0"))->Planets.Num(), 2);
		TestEqual(TEXT("second orbit members"), System->FindOrbit(TEXT("orbit-1"))->Planets.Num(), 1);
		TestFalse(TEXT("spawn and replacement do not dirty level"), World->GetPackage()->IsDirty());
		System->DestroyBodies();
		TestEqual(TEXT("empty registry"), System->GetPlanets().Num(), 0);
		TestFalse(TEXT("destruction does not dirty level"), World->GetPackage()->IsDirty());
	});

	It("composes rigid system transforms and injects planet parameters", [this]()
	{
		const FTransform Transform(FRotator(20, 35, 10), FVector(600, 700, 800), FVector(5, 2, 3));
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition, Transform);
		AStellarOrbitActor* Orbit = System->FindOrbit(TEXT("orbit-1"));
		APlanet* Planet = System->FindPlanet(TEXT("planet-2"));
		AStar* Star = System->FindStar(TEXT("star-0"));
		if (!TestNotNull(TEXT("orbit"), Orbit) || !TestNotNull(TEXT("planet"), Planet) || !TestNotNull(TEXT("star"), Star)) return;
		const FTransform Rigid(Transform.GetRotation(), Transform.GetLocation());
		const FTransform ExpectedOrbit = StellarOrbitMath::OrbitLocalTransform(Definition->Orbits[1]) * Rigid;
		TestTrue(TEXT("orbit world transform excludes scale"), Orbit->GetActorTransform().Equals(ExpectedOrbit, 0.01));
		TestTrue(TEXT("planet initial phase"), Planet->GetActorLocation().Equals(Orbit->GetOrbitPosition(90.f), 0.01));
		const FTransform ExpectedStar = FTransform(Definition->Stars[0].InitialTransform.GetRotation(),
			Definition->Stars[0].InitialTransform.GetLocation()) * Rigid;
		TestTrue(TEXT("star ignores both transform scales"), Star->GetActorTransform().Equals(ExpectedStar, 0.01));
		TestEqual(TEXT("time scale"), Planet->TimeScale, 2.f);
		TestEqual(TEXT("speed"), Planet->OrbitalSpeedDegS, Definition->Planets[2].OrbitalSpeedDegS);
	});

	It("passes each planet entry's VisualId to its planet and keeps the planet's own for None", [this]()
	{
		FStellarScopedPlanetVisual PlanetVisual(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		PlanetVisual.Visual->Visuals.AddDefaulted_GetRef().Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		PlanetVisual.Visual->AssignMissingIds();
		Definition->Planets[2].VisualId = TEXT("visual-1");
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* WithEntryVisual = System->FindPlanet(TEXT("planet-2"));
		APlanet* WithOwnVisual = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("entry planet"), WithEntryVisual) || !TestNotNull(TEXT("own planet"), WithOwnVisual)) return;
		TestEqual(TEXT("entry visual"), WithEntryVisual->VisualId, FName(TEXT("visual-1")));
		// A spawned native actor does not copy runtime edits of its class defaults, so its own VisualId is None.
		TestTrue(TEXT("own visual kept"), WithOwnVisual->VisualId.IsNone());
	});

	It("configures a planet's cargo receiver from its attributes row and leaves a planet without a row at None", [this]()
	{
		UPlanetAttributeDefinition* Attributes = NewObject<UPlanetAttributeDefinition>();
		Attributes->System = Definition;
		FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
		Row.PlanetId = TEXT("planet-0");
		Row.Colour = EPlanetColour::Green;
		Row.SatisfactionTarget = 4;
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		System->PlanetAttributes = Attributes;
		System->RebuildBodies();
		APlanet* WithRow = System->FindPlanet(TEXT("planet-0"));
		APlanet* WithoutRow = System->FindPlanet(TEXT("planet-1"));
		if (!TestNotNull(TEXT("planet with a row"), WithRow) || !TestNotNull(TEXT("planet without a row"), WithoutRow)) return;
		const UCargoReceiverComponent* Receiver = WithRow->GetCargoReceiver();
		TestEqual(TEXT("colour"), Receiver->Colour, EPlanetColour::Green);
		TestEqual(TEXT("target"), Receiver->SatisfactionTarget, 4);
		TestEqual(TEXT("surface radius"), Receiver->SurfaceRadiusCm, WithRow->GetBodyRadiusCm());
		TestEqual(TEXT("no row, no colour"), WithoutRow->GetCargoReceiver()->Colour, EPlanetColour::None);
	});

	It("rebuilds world line points after a completed editor transform edit", [this]()
	{
		Definition->OrbitLineMaterial = NewObject<UMaterialInstanceConstant>();
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		const FTransform Transform(FRotator(30, 50, 20), FVector(1000, 2000, 3000), FVector(4, 2, 3));
		System->SetActorTransform(Transform);
		static_cast<AActor*>(System)->PostEditMove(true);
		AStellarOrbitActor* Orbit = System->FindOrbit(TEXT("orbit-0"));
		if (!TestNotNull(TEXT("orbit"), Orbit)) return;
		const FVector Expected = FTransform(Transform.GetRotation(), Transform.GetLocation()).TransformPosition(FVector(5000, 0, 0));
		TestTrue(TEXT("rigid orbit position"), Orbit->GetOrbitPosition(0).Equals(Expected, 0.01));
		UProceduralMeshComponent* Line = Orbit->FindComponentByClass<UProceduralMeshComponent>();
		const FProcMeshSection* Section = Line->GetProcMeshSection(0);
		if (!TestNotNull(TEXT("ribbon section"), Section)) return;
		TestTrue(TEXT("world line point"), Line->GetComponentTransform().TransformPosition(Section->ProcVertexBuffer[0].Position).Equals(Expected, 0.01));
		TestTrue(TEXT("planet position"), System->FindPlanet(TEXT("planet-0"))->GetActorLocation().Equals(Expected, 0.01));
	});

	It("rebuilds after committed definition edits and undo but ignores interactive edits", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		Definition->Orbits[0].SemiMajorAxis = 9000.f;
		StellarSystemActorTest::NotifyDefinition(Definition, EPropertyChangeType::Interactive);
		TestTrue(TEXT("interactive keeps bodies"), System->FindPlanet(TEXT("planet-0")) == Original);
		StellarSystemActorTest::NotifyDefinition(Definition);
		APlanet* Updated = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("updated planet"), Updated)) return;
		TestTrue(TEXT("new body"), Updated != Original);
		TestFalse(TEXT("old body destroyed"), IsValid(Original));
		TestTrue(TEXT("updated orbit position"), Updated->GetActorLocation().Equals(FVector(9000, 0, 0), 0.01));
		Definition->Orbits[0].SemiMajorAxis = 5000.f;
		Definition->PostEditUndo();
		TestTrue(TEXT("undo rebuilds"), System->FindPlanet(TEXT("planet-0")) != Updated);
		TestTrue(TEXT("undo position"), System->FindPlanet(TEXT("planet-0"))->GetActorLocation().Equals(FVector(5000, 0, 0), 0.01));
	});

	It("leaves weak references to old bodies null after a rebuild and finds the new bodies by ID", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		const TWeakObjectPtr<APlanet> OldPlanet = System->FindPlanet(TEXT("planet-0"));
		const TWeakObjectPtr<AStellarOrbitActor> OldOrbit = System->FindOrbit(TEXT("orbit-0"));
		const TWeakObjectPtr<AStar> OldStar = System->FindStar(TEXT("star-0"));
		if (!TestTrue(TEXT("bodies before rebuild"), OldPlanet.IsValid() && OldOrbit.IsValid() && OldStar.IsValid())) return;
		StellarSystemActorTest::NotifyDefinition(Definition);
		TestFalse(TEXT("old planet"), OldPlanet.IsValid());
		TestFalse(TEXT("old orbit"), OldOrbit.IsValid());
		TestFalse(TEXT("old star"), OldStar.IsValid());
		APlanet* Planet = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("new planet"), Planet)) return;
		TestTrue(TEXT("new planet orbit"), Planet->Orbit == System->FindOrbit(TEXT("orbit-0")));
		TestNotNull(TEXT("new star"), System->FindStar(TEXT("star-0")));
	});

	It("filters definition notifications and keeps shared systems independent", [this]()
	{
		AStellarSystemActor* A = StellarSystemActorTest::MakeSystem(World, Definition);
		AStellarSystemActor* B = StellarSystemActorTest::MakeSystem(World, StellarSystemActorTest::MakeDefinition());
		AStellarSystemActor* Shared = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* OldA = A->FindPlanet(TEXT("planet-0"));
		APlanet* OldB = B->FindPlanet(TEXT("planet-0"));
		APlanet* OldShared = Shared->FindPlanet(TEXT("planet-0"));
		StellarSystemActorTest::NotifyDefinition(Definition);
		TestTrue(TEXT("A rebuilt"), A->FindPlanet(TEXT("planet-0")) != OldA);
		TestTrue(TEXT("B unchanged"), B->FindPlanet(TEXT("planet-0")) == OldB);
		TestTrue(TEXT("shared rebuilt"), Shared->FindPlanet(TEXT("planet-0")) != OldShared);
		TestTrue(TEXT("distinct instances"), A->FindPlanet(TEXT("planet-0")) != Shared->FindPlanet(TEXT("planet-0")));
	});

	It("rebuilds only the systems that use the visual and removes its delegate on world cleanup", [this]()
	{
		FStellarScopedPlanetVisual UsedVisual(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		AStellarSystemActor* A = StellarSystemActorTest::MakeSystem(World, Definition);
		UStellarSystemDefinition* WithoutPlanets = StellarSystemActorTest::MakeDefinition();
		WithoutPlanets->Planets.Reset();
		AStellarSystemActor* B = StellarSystemActorTest::MakeSystem(World, WithoutPlanets);
		TestTrue(TEXT("A depends on the visual"), A->DependsOn(UsedVisual.Visual.Get()));
		TestFalse(TEXT("B does not"), B->DependsOn(UsedVisual.Visual.Get()));
		APlanet* OldA = A->FindPlanet(TEXT("planet-0"));
		AStar* OldB = B->FindStar(TEXT("star-0"));
		FPropertyChangedEvent Event(nullptr, EPropertyChangeType::ValueSet);

		UPlanetVisualDefinition* Unrelated = NewObject<UPlanetVisualDefinition>();
		Unrelated->PostEditChangeProperty(Event);
		TestTrue(TEXT("A kept for an unrelated visual"), A->FindPlanet(TEXT("planet-0")) == OldA);

		UsedVisual.Visual->PostEditChangeProperty(Event);
		TestTrue(TEXT("A rebuilt for its visual"), A->FindPlanet(TEXT("planet-0")) != OldA);
		TestTrue(TEXT("B kept"), B->FindStar(TEXT("star-0")) == OldB);
		UStellarSystemSubsystem* Subsystem = World->GetSubsystem<UStellarSystemSubsystem>();
		TestTrue(TEXT("delegate bound"), FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(Subsystem));
		World->CleanupWorld();
		TestFalse(TEXT("delegate removed"), FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(Subsystem));
	});

	It("rebuilds a system when its read asset is removed", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("planet before the removal"), Original)) return;

		World->GetSubsystem<UStellarSystemSubsystem>()->HandleAssetRemoved(FAssetData(Definition));

		APlanet* Rebuilt = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("planet after the removal"), Rebuilt)) return;
		TestTrue(TEXT("the registry holds a different actor"), Rebuilt != Original);
	});

	It("keeps the bodies when an unrelated asset is removed", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		UStellarSystemSubsystem* Subsystem = World->GetSubsystem<UStellarSystemSubsystem>();

		Subsystem->HandleAssetRemoved(FAssetData(StellarSystemActorTest::MakeDefinition()));
		Subsystem->HandleAssetRemoved(FAssetData());

		TestTrue(TEXT("the planet is kept"), System->FindPlanet(TEXT("planet-0")) == Original);
	});

	It("keeps the bodies when a body's own component is replaced", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("planet before the replacement"), Original)) return;
		FCoreUObjectDelegates::FReplacementObjectMap Replaced;
		Replaced.Add(Original->GetRootComponent(), Original->GetRootComponent());

		World->GetSubsystem<UStellarSystemSubsystem>()->HandleObjectsReplaced(Replaced);

		TestTrue(TEXT("the planet is kept"), System->FindPlanet(TEXT("planet-0")) == Original);
	});

	It("rebuilds a system when its definition is replaced", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("planet before the replacement"), Original)) return;
		FCoreUObjectDelegates::FReplacementObjectMap Replaced;
		Replaced.Add(Definition, Definition);

		World->GetSubsystem<UStellarSystemSubsystem>()->HandleObjectsReplaced(Replaced);

		TestTrue(TEXT("the registry holds a different actor"), System->FindPlanet(TEXT("planet-0")) != Original);
	});

	It("keeps its bodies when every actor reruns its construction script", [this]()
	{
		UClass* BlueprintStarClass = LoadClass<AStar>(nullptr, TEXT("/Game/Stellar/BP_Star.BP_Star_C"));
		if (!TestNotNull(TEXT("blueprint star class"), BlueprintStarClass)) return;
		for (FStarDefinition& Star : Definition->Stars)
		{
			Star.StarClass = BlueprintStarClass;
		}
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		AStar* Original = System->FindStar(TEXT("star-0"));
		if (!TestNotNull(TEXT("star before the reruns"), Original)) return;

		int32 BroadcastCount = 0;
		const FDelegateHandle CountHandle = FCoreUObjectDelegates::OnObjectsReplaced.AddLambda(
			[&BroadcastCount](const FCoreUObjectDelegates::FReplacementObjectMap&) { ++BroadcastCount; });
		// The snapshot bound is deliberate: a regression that spawns actors fails instead of hanging.
		const int32 ActorCountBefore = World->PersistentLevel->Actors.Num();
		for (int32 Index = 0; Index < ActorCountBefore; ++Index)
		{
			if (AActor* Actor = World->PersistentLevel->Actors[Index])
			{
				Actor->RerunConstructionScripts();
			}
		}
		FCoreUObjectDelegates::OnObjectsReplaced.Remove(CountHandle);

		TestTrue(TEXT("the reruns broadcast OnObjectsReplaced"), BroadcastCount > 0);
		TestTrue(TEXT("the star is kept"), System->FindStar(TEXT("star-0")) == Original);
		TestEqual(TEXT("no actor is added"), World->PersistentLevel->Actors.Num(), ActorCountBefore);
	});

	It("destroys bodies on unregister and recreates them on register or undo", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Old = System->FindPlanet(TEXT("planet-0"));
		static_cast<AActor*>(System)->UnregisterAllComponents();
		TestFalse(TEXT("old body destroyed"), IsValid(Old));
		TestEqual(TEXT("empty registry"), System->GetPlanets().Num(), 0);
		System->RegisterAllComponents();
		TestEqual(TEXT("registry restored"), System->GetPlanets().Num(), 3);
		Old = System->FindPlanet(TEXT("planet-0"));
		static_cast<AActor*>(System)->PostEditUndo();
		TestTrue(TEXT("system undo rebuilds"), System->FindPlanet(TEXT("planet-0")) != Old);
		System->Definition = nullptr;
		System->RebuildBodies();
		TestEqual(TEXT("clearing definition removes bodies"), System->GetPlanets().Num(), 0);
	});

	It("creates independent registries when a system is duplicated", [this]()
	{
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		APlanet* Original = System->FindPlanet(TEXT("planet-0"));
		AStellarSystemActor* Copy = DuplicateObject<AStellarSystemActor>(System, World->PersistentLevel);
		Copy->RegisterAllComponents();
		TestTrue(TEXT("original remains alive"), IsValid(Original));
		TestTrue(TEXT("original registry unchanged"), System->FindPlanet(TEXT("planet-0")) == Original);
		TestEqual(TEXT("copy registry"), Copy->GetPlanets().Num(), 3);
		TestTrue(TEXT("copy has its own bodies"), Copy->FindPlanet(TEXT("planet-0")) != Original);
		Copy->DestroyBodies();
		static_cast<AActor*>(Copy)->UnregisterAllComponents();
	});

	It("spawns only structurally valid entries and tolerates wrong class types", [this]()
	{
		Definition->Planets[1].PlanetId = Definition->Planets[0].PlanetId;
		Definition->Planets[2].OrbitId = TEXT("missing");
		Definition->Stars[0].StarClass = TSoftClassPtr<AStar>(FSoftObjectPath(APlanet::StaticClass()));
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(World, Definition);
		TestEqual(TEXT("valid planet remains"), System->GetPlanets().Num(), 1);
		TestNull(TEXT("wrong star type skipped"), System->FindStar(TEXT("star-0")));
		TestNotNull(TEXT("unrelated orbit retained"), System->FindOrbit(TEXT("orbit-1")));
	});

	It("builds game bodies when the level's actors initialize, before the first observing actor begins play", [this]()
	{
		UWorld* GameWorld = StellarSystemActorTest::MakeGameWorld();
		AStellarBeginPlayProbe* Probe = GameWorld->SpawnActor<AStellarBeginPlayProbe>();
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(GameWorld, Definition);
		TestEqual(TEXT("no bodies before the actors initialize"), System->GetPlanets().Num(), 0);
		GameWorld->InitializeActorsForPlay(FURL());
		TestEqual(TEXT("game registry"), System->GetPlanets().Num(), 3);
		GameWorld->BeginPlay();
		TestEqual(TEXT("probe saw all planets in BeginPlay"), Probe->PlanetCountAtBeginPlay, 3);
		GEngine->DestroyWorldContext(GameWorld);
		GameWorld->DestroyWorld(false);
	});

	It("builds the bodies of a system spawned after the game world began play", [this]()
	{
		UWorld* GameWorld = StellarSystemActorTest::MakeGameWorld();
		GameWorld->SpawnActor<AStellarBeginPlayProbe>();
		GameWorld->InitializeActorsForPlay(FURL());
		GameWorld->BeginPlay();
		AStellarSystemActor* System = StellarSystemActorTest::MakeSystem(GameWorld, Definition);
		TestEqual(TEXT("late system registry"), System->GetPlanets().Num(), 3);
		APlanet* Planet = System->FindPlanet(TEXT("planet-0"));
		TestTrue(TEXT("late bodies began play"), Planet && Planet->HasActorBegunPlay());
		GEngine->DestroyWorldContext(GameWorld);
		GameWorld->DestroyWorld(false);
	});
}

#endif
