#include "Misc/AutomationTest.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ViewFlowLibrary.h"
#include "ViewFlowSubjectPreview.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

BEGIN_DEFINE_SPEC(FViewFlowDirectorSpec, "ViewFlow.Director",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowAsset* Asset = nullptr;
	AViewFlowTestDirector* Director = nullptr;
	AViewFlowTestPawn* Pawn = nullptr;
	TArray<FString> EventLog;
	IConsoleVariable* BootToStart = nullptr;
	int32 BootToStartBefore = 0;

	void AddRecordedEvent(FViewFlowTransition& Transition, const EViewFlowMoment When, const TCHAR* Label)
	{
		UViewFlowRecordingAction* Action = NewObject<UViewFlowRecordingAction>(Asset);
		Action->Label = Label;
		Action->Log = &EventLog;
		FViewFlowEvent& Event = Transition.Events.AddDefaulted_GetRef();
		Event.When = When;
		Event.Action = Action;
	}

	/** Advances in small steps until the transition completes; the steps are dyadic so the maths stays exact. */
	void StepToEnd()
	{
		for (int32 Step = 0; Step < 40 && Director->IsTransitioning(); ++Step)
		{
			Director->Advance(0.0625f);
		}
	}

	int32 CountEvents(const TCHAR* Label) const
	{
		return EventLog.FilterByPredicate([Label](const FString& Entry) { return Entry == Label; }).Num();
	}

	bool EventsAre(const TArray<FString>& Expected) const
	{
		return EventLog == Expected;
	}

	/** Gives the actor a movable root; an actor without a root cannot move, and the director moves only movable roots. */
	void GiveMovableRoot(AActor* Actor)
	{
		USceneComponent* Root = NewObject<USceneComponent>(Actor);
		Root->SetMobility(EComponentMobility::Movable);
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();
	}

	AActor* SpawnMovableActor(const FVector& Location)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		GiveMovableRoot(Actor);
		Actor->SetActorLocation(Location);
		return Actor;
	}

	UMaterialInterface* LoadMaterial(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		TestNotNull(Path, Material);
		return Material;
	}

	UMaterialInterface* MakeInstanceOf(UMaterialInterface* Parent)
	{
		UMaterialInstanceConstant* Instance = NewObject<UMaterialInstanceConstant>(GetTransientPackage());
		Instance->SetParentEditorOnly(Parent);
		return Instance;
	}

	/** A mesh actor whose only slot uses Material; null leaves the mesh's own default. */
	AActor* SpawnMeshActor(UMaterialInterface* Material)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Actor);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		if (Material)
		{
			Mesh->SetMaterial(0, Material);
		}
		Actor->SetRootComponent(Mesh);
		Actor->AddInstanceComponent(Mesh);
		Mesh->RegisterComponent();
		return Actor;
	}

	void TestNear(const TCHAR* What, const float Actual, const float Expected, const float Tolerance = 1e-3f)
	{
		TestTrue(FString::Printf(TEXT("%s: %.5f is %.5f"), What, Actual, Expected), FMath::IsNearlyEqual(Actual, Expected, Tolerance));
	}

	/** An actor with one point light of the given authored intensity. */
	UPointLightComponent* SpawnLight(const float Intensity)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UPointLightComponent* Light = NewObject<UPointLightComponent>(Actor);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensity(Intensity);
		Actor->SetRootComponent(Light);
		Actor->AddInstanceComponent(Light);
		Light->RegisterComponent();
		Director->TestMenuActors.Add(Actor);
		return Light;
	}

	bool TintIs(const FLinearColor& Expected) const
	{
		return Director->GetSceneTint().Equals(Expected, 1e-4f);
	}

END_DEFINE_SPEC(FViewFlowDirectorSpec)

void FViewFlowDirectorSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		// AActor::ProcessEvent, which Execute_SetFlowControlled goes through, does nothing before the actors are initialized.
		World->InitializeActorsForPlay(FURL());
		EventLog.Reset();

		Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		Asset->Views = {
			ViewFlowTest::MakeView(TEXT("main"), TEXT("gameplay"), 1.f, true),
			ViewFlowTest::MakeView(TEXT("gameplay"), TEXT("ending"), 0.f),
			ViewFlowTest::MakeView(TEXT("ending"), TEXT("main"), 0.f, true),
		};
		Asset->StartView = TEXT("main");
		Asset->Defaults.DurationSec = 1.f;
		Asset->Defaults.Ease = EViewFlowEase::Linear;
		Asset->Defaults.CoverWindow = FVector2D(0.25, 0.75);

		FViewFlowTransition& Everything = Asset->Transitions.AddDefaulted_GetRef();
		Everything.From = TEXT("Any");
		Everything.To = TEXT("Any");
		AddRecordedEvent(Everything, EViewFlowMoment::Start, TEXT("Start"));
		AddRecordedEvent(Everything, EViewFlowMoment::CoverBoundary, TEXT("CoverBoundary"));
		AddRecordedEvent(Everything, EViewFlowMoment::Arrival, TEXT("Arrival"));

		Pawn = World->SpawnActor<AViewFlowTestPawn>();
		GiveMovableRoot(Pawn);
		Director = World->SpawnActor<AViewFlowTestDirector>();
		Director->Flow = Asset;
		Director->TestSubject = Pawn;

		BootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		TestNotNull(TEXT("viewflow.BootToStart"), BootToStart);
		BootToStartBefore = BootToStart ? BootToStart->GetInt() : 0;
	});

	AfterEach([this]()
	{
		if (BootToStart)
		{
			BootToStart->Set(BootToStartBefore, ECVF_SetByCode);
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Director = nullptr;
		Pawn = nullptr;
	});

	Describe("Event order", [this]()
	{
		It("runs Start, CoverBoundary and Arrival in order when the cover leaves 1", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			TestTrue(TEXT("Start runs at u = 0"), EventsAre({ TEXT("Start") }));

			Director->Advance(0.25f);
			TestEqual(TEXT("the cover holds before the window"), Director->GetCover(), 1.f);
			TestTrue(TEXT("no boundary yet"), EventsAre({ TEXT("Start") }));

			Director->Advance(0.125f);
			TestTrue(TEXT("the boundary runs once the cover leaves 1"), EventsAre({ TEXT("Start"), TEXT("CoverBoundary") }));

			StepToEnd();
			TestTrue(TEXT("order"), EventsAre({ TEXT("Start"), TEXT("CoverBoundary"), TEXT("Arrival") }));
			TestTrue(TEXT("arrived"), Director->GetCurrentView() == TEXT("gameplay") && !Director->IsTransitioning());
			TestEqual(TEXT("cover at arrival"), Director->GetCover(), 0.f);
		});

		It("runs CoverBoundary once, and before Arrival, when the cover reaches 1", [this]()
		{
			Director->Snap(TEXT("ending"));
			Director->GoTo(TEXT("main"));
			Director->Advance(0.5f);
			TestEqual(TEXT("the cover is halfway at the middle of the window"), Director->GetCover(), 0.5f);
			TestEqual(TEXT("no boundary below 1"), CountEvents(TEXT("CoverBoundary")), 0);

			StepToEnd();
			TestTrue(TEXT("order"), EventsAre({ TEXT("Start"), TEXT("CoverBoundary"), TEXT("Arrival") }));
		});

		It("runs CoverBoundary once for a single step across the whole transition", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Advance(5.f);
			TestTrue(TEXT("order"), EventsAre({ TEXT("Start"), TEXT("CoverBoundary"), TEXT("Arrival") }));
		});

		It("skips CoverBoundary when the cover stays below 1", [this]()
		{
			Director->Snap(TEXT("gameplay"));
			Director->Next();
			StepToEnd();
			TestTrue(TEXT("order"), EventsAre({ TEXT("Start"), TEXT("Arrival") }));
		});

		It("skips CoverBoundary when the cover stays at 1", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("main"));
			StepToEnd();
			TestTrue(TEXT("order"), EventsAre({ TEXT("Start"), TEXT("Arrival") }));
		});
	});

	Describe("Commands", [this]()
	{
		It("ignores GoTo and Next while a transition runs", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Advance(0.125f);

			Director->GoTo(TEXT("ending"));
			Director->Next();
			TestTrue(TEXT("target"), Director->GetTargetView() == TEXT("gameplay"));
			TestTrue(TEXT("still transitioning"), Director->IsTransitioning());
			TestEqual(TEXT("no second Start"), CountEvents(TEXT("Start")), 1);
		});

		It("makes Next follow the current view's Next View", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Next();
			StepToEnd();
			TestTrue(TEXT("main to gameplay"), Director->GetCurrentView() == TEXT("gameplay"));
			Director->Next();
			StepToEnd();
			TestTrue(TEXT("gameplay to ending"), Director->GetCurrentView() == TEXT("ending"));
			Director->Next();
			StepToEnd();
			TestTrue(TEXT("ending to main"), Director->GetCurrentView() == TEXT("main"));
		});

		It("ignores a view that does not exist", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("lobby"));
			Director->Snap(TEXT("lobby"));
			TestTrue(TEXT("stays in main"), Director->GetCurrentView() == TEXT("main") && !Director->IsTransitioning());
		});

		It("runs no events and no transition for Snap", [this]()
		{
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("view"), Director->GetCurrentView() == TEXT("main"));
			TestEqual(TEXT("cover"), Director->GetCover(), 1.f);
			TestFalse(TEXT("transitioning"), Director->IsTransitioning());

			Director->Snap(TEXT("gameplay"));
			TestEqual(TEXT("cover follows the view"), Director->GetCover(), 0.f);
			TestTrue(TEXT("no events"), EventLog.IsEmpty());
		});

		It("lets Snap cancel a running transition without events", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Snap(TEXT("ending"));
			EventLog.Reset();
			Director->Advance(5.f);
			TestTrue(TEXT("view"), Director->GetCurrentView() == TEXT("ending") && !Director->IsTransitioning());
			TestTrue(TEXT("no events after the snap"), EventLog.IsEmpty());
		});
	});

	Describe("Subject control", [this]()
	{
		It("takes the subject over when a transition into a Control Subject view starts and releases it on arrival elsewhere", [this]()
		{
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("main takes the subject"), Pawn->ControlCalls == TArray<bool>({ true }));

			Director->Next();
			TestTrue(TEXT("leaving main keeps it until arrival"), Pawn->ControlCalls == TArray<bool>({ true }));
			StepToEnd();
			TestTrue(TEXT("arriving in gameplay releases it"), Pawn->ControlCalls == TArray<bool>({ true, false }));

			Director->Next();
			TestTrue(TEXT("entering ending takes it"), Pawn->ControlCalls == TArray<bool>({ true, false, true }));
			StepToEnd();

			Director->Next();
			StepToEnd();
			TestTrue(TEXT("ending to main keeps it, with no extra call"), Pawn->ControlCalls == TArray<bool>({ true, false, true }));

			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("Snap out of a controlled view releases it"), Pawn->ControlCalls == TArray<bool>({ true, false, true, false }));
		});

		It("does nothing for a subject that lacks the interface", [this]()
		{
			APawn* Plain = World->SpawnActor<APawn>();
			Director->TestSubject = Plain;
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("view"), Director->GetCurrentView() == TEXT("main"));
			TestTrue(TEXT("the pawn with the interface is untouched"), Pawn->ControlCalls.IsEmpty());
		});

		It("gives the subject back when the director ends play", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->EndPlayForTest();
			TestTrue(TEXT("released on EndPlay"), Pawn->ControlCalls == TArray<bool>({ true, false }));
		});
	});

	Describe("Subject speed", [this]()
	{
		It("ramps the speed scale from 1 to 0 over the transition that takes the subject over", [this]()
		{
			Director->Snap(TEXT("gameplay"));
			Director->Next();
			for (int32 Step = 0; Step < 4; ++Step)
			{
				Director->Advance(0.25f);
			}
			TestTrue(TEXT("1 at GoTo, then 1 - Eased, then 0 on arrival"), Pawn->SpeedScales == TArray<float>({ 1.f, 0.75f, 0.5f, 0.25f, 0.f }));
		});

		It("keeps the scale at 0 in later transitions while the subject stays controlled", [this]()
		{
			Director->Snap(TEXT("gameplay"));
			Director->Next();
			StepToEnd();
			Pawn->SpeedScales.Reset();

			Director->Next();
			StepToEnd();
			TestFalse(TEXT("ending to main sends scales"), Pawn->SpeedScales.IsEmpty());
			TestTrue(TEXT("every scale is 0"), !Pawn->SpeedScales.ContainsByPredicate([](const float Scale) { return Scale != 0.f; }));
		});

		It("sends 0 when Snap takes the subject over", [this]()
		{
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("one scale of 0"), Pawn->SpeedScales == TArray<float>({ 0.f }));
		});

		It("sends no scale to a subject the flow does not control", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Next();
			StepToEnd();
			Pawn->SpeedScales.Reset();

			Director->Snap(TEXT("gameplay"));
			Director->Advance(0.25f);
			TestTrue(TEXT("no scale in gameplay"), Pawn->SpeedScales.IsEmpty());
		});
	});

	Describe("Menu scene", [this]()
	{
		It("shows the menu actors while the cover is above 0 and hides them at 0", [this]()
		{
			AActor* MenuActor = World->SpawnActor<AActor>();
			Director->TestMenuActors.Add(MenuActor);

			Director->Snap(TEXT("main"));
			TestFalse(TEXT("shown at cover 1"), MenuActor->IsHidden());
			TestFalse(TEXT("collision stays off when shown"), MenuActor->GetActorEnableCollision());

			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("hidden at cover 0"), MenuActor->IsHidden());
			TestFalse(TEXT("collision off when hidden"), MenuActor->GetActorEnableCollision());
		});

		It("shows the menu actors as soon as the cover leaves 0 during a transition", [this]()
		{
			AActor* MenuActor = World->SpawnActor<AActor>();
			Director->TestMenuActors.Add(MenuActor);
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Advance(0.5f);
			Director->Apply();
			TestFalse(TEXT("shown while the cover is 0.5"), MenuActor->IsHidden());
			StepToEnd();
			Director->Apply();
			TestTrue(TEXT("hidden on arrival at cover 0"), MenuActor->IsHidden());
		});
	});

	Describe("Menu scene follow", [this]()
	{
		It("moves the menu actors with the subject every tick while the subject is controlled", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(MenuActor);
			Pawn->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("the scene moves to the subject when control starts"), MenuActor->GetActorLocation().Equals(FVector(1000.0, 0.0, 0.0), 1e-3));

			Pawn->SetActorLocation(FVector(1500.0, 200.0, 0.0));
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("the scene keeps the same offset to the subject"), MenuActor->GetActorLocation().Equals(FVector(1500.0, 200.0, 0.0), 1e-3));
		});

		It("stops following once the subject is released", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(MenuActor);
			Director->Snap(TEXT("main"));
			Director->Snap(TEXT("gameplay"));
			const FVector Before = MenuActor->GetActorLocation();

			Pawn->SetActorLocation(FVector(800.0, 0.0, 0.0));
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("unchanged"), MenuActor->GetActorLocation().Equals(Before, 1e-3));
		});

		It("leaves a menu actor that appears later aligned to the unchanged anchor", [this]()
		{
			Pawn->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->Snap(TEXT("main"));
			ViewFlowTest::StepFrame(*Director, 0.f);

			AActor* LateActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(LateActor);
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("moved by the full offset, not left behind"), LateActor->GetActorLocation().Equals(FVector(1000.0, 0.0, 0.0), 1e-3));
		});
	});

	Describe("Taking control", [this]()
	{
		It("takes the subject and moves and cuts the scene at once when GoTo enters a controlled view", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(MenuActor);
			Pawn->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("released view: no control"), Pawn->ControlCalls.IsEmpty());

			Director->GoTo(TEXT("main"));
			TestTrue(TEXT("control taken once"), Pawn->ControlCalls == TArray<bool>({ true }));
			TestTrue(TEXT("scene already at the subject"), MenuActor->GetActorLocation().Equals(FVector(1000.0, 0.0, 0.0), 1e-3));
			TestEqual(TEXT("one camera cut"), Director->CameraCuts, 1);
		});

		It("follows without a cut while controlled and cuts again on the next take-over", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(MenuActor);
			Pawn->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->Snap(TEXT("main"));
			TestEqual(TEXT("cut on take-over"), Director->CameraCuts, 1);

			Pawn->SetActorLocation(FVector(1500.0, 200.0, 0.0));
			Director->Apply();
			TestTrue(TEXT("followed"), MenuActor->GetActorLocation().Equals(FVector(1500.0, 200.0, 0.0), 1e-3));
			TestEqual(TEXT("no cut while following"), Director->CameraCuts, 1);

			Director->Next();
			StepToEnd();
			Pawn->SetActorLocation(FVector(3000.0, 0.0, 0.0));
			Director->Next();
			TestEqual(TEXT("cut on the second take-over"), Director->CameraCuts, 2);
			TestTrue(TEXT("scene at the subject"), MenuActor->GetActorLocation().Equals(FVector(3000.0, 0.0, 0.0), 1e-3));
		});

		It("does not cut when there are no menu actors", [this]()
		{
			Pawn->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("subject taken"), Pawn->ControlCalls == TArray<bool>({ true }));
			TestEqual(TEXT("no cut"), Director->CameraCuts, 0);
		});

		It("does not cut when the subject already sits at the anchor", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector(50.0, 0.0, 0.0));
			Director->TestMenuActors.Add(MenuActor);
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("subject taken"), Pawn->ControlCalls == TArray<bool>({ true }));
			TestTrue(TEXT("scene not moved"), MenuActor->GetActorLocation().Equals(FVector(50.0, 0.0, 0.0), 1e-3));
			TestEqual(TEXT("no cut"), Director->CameraCuts, 0);
		});

		It("does not take, move or cut for a subject without the interface", [this]()
		{
			AActor* MenuActor = SpawnMovableActor(FVector::ZeroVector);
			Director->TestMenuActors.Add(MenuActor);
			APawn* Plain = World->SpawnActor<APawn>();
			GiveMovableRoot(Plain);
			Plain->SetActorLocation(FVector(1000.0, 0.0, 0.0));
			Director->TestSubject = Plain;

			Director->Snap(TEXT("gameplay"));
			Director->GoTo(TEXT("main"));
			Director->Apply();
			TestTrue(TEXT("no control call"), Pawn->ControlCalls.IsEmpty());
			TestTrue(TEXT("scene not moved"), MenuActor->GetActorLocation().Equals(FVector::ZeroVector, 1e-3));
			TestEqual(TEXT("no cut"), Director->CameraCuts, 0);
		});
	});

	Describe("Menu materials", [this]()
	{
		const TCHAR* OpaquePath = TEXT("/ViewFlow/M_ViewFlowMenuOpaque.M_ViewFlowMenuOpaque");
		const TCHAR* OtherPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

		It("accepts an instance of the opaque menu parent without logging", [this, OpaquePath]()
		{
			AActor* Actor = SpawnMeshActor(MakeInstanceOf(LoadMaterial(OpaquePath)));
			FViewFlowMenuSceneInstance Scene;
			TArray<AActor*> Actors = { Actor };
			TestEqual(TEXT("problems"), Scene.CheckMaterialsOnce(Actors), 0);
		});

		It("accepts an instance of the lit menu parent without logging", [this]()
		{
			AActor* Actor = SpawnMeshActor(MakeInstanceOf(LoadMaterial(TEXT("/ViewFlow/M_ViewFlowMenuLit.M_ViewFlowMenuLit"))));
			FViewFlowMenuSceneInstance Scene;
			TArray<AActor*> Actors = { Actor };
			TestEqual(TEXT("problems"), Scene.CheckMaterialsOnce(Actors), 0);
		});

		It("logs an error for another parent and checks only once", [this, OtherPath]()
		{
			AActor* Actor = SpawnMeshActor(MakeInstanceOf(LoadMaterial(OtherPath)));
			FViewFlowMenuSceneInstance Scene;
			TArray<AActor*> Actors = { Actor };
			AddExpectedError(TEXT("must be instances of M_ViewFlowMenuOpaque"), EAutomationExpectedErrorFlags::Contains, 1);
			TestEqual(TEXT("problems"), Scene.CheckMaterialsOnce(Actors), 1);
			TestEqual(TEXT("second call is silent"), Scene.CheckMaterialsOnce(Actors), 0);
		});

		It("skips the subject preview actor", [this]()
		{
			AViewFlowSubjectPreview* Preview = World->SpawnActor<AViewFlowSubjectPreview>();
			UStaticMeshComponent* PreviewMesh = Preview->FindComponentByClass<UStaticMeshComponent>();
			TestNotNull(TEXT("preview mesh"), PreviewMesh);
			PreviewMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			TestTrue(TEXT("the preview mesh has a slot to check"), PreviewMesh->GetNumMaterials() > 0);

			FViewFlowMenuSceneInstance Scene;
			TArray<AActor*> Actors = { Preview };
			TestEqual(TEXT("problems"), Scene.CheckMaterialsOnce(Actors), 0);
		});

		It("checks nothing until there are actors", [this, OtherPath]()
		{
			FViewFlowMenuSceneInstance Scene;
			TestEqual(TEXT("empty"), Scene.CheckMaterialsOnce(TArray<AActor*>()), 0);

			AActor* Actor = SpawnMeshActor(LoadMaterial(OtherPath));
			TArray<AActor*> Actors = { Actor };
			AddExpectedError(TEXT("must be instances of M_ViewFlowMenuOpaque"), EAutomationExpectedErrorFlags::Contains, 1);
			TestEqual(TEXT("the first non-empty call checks"), Scene.CheckMaterialsOnce(Actors), 1);
		});

		It("runs the check from Apply, once", [this, OtherPath]()
		{
			Director->TestMenuActors.Add(SpawnMeshActor(LoadMaterial(OtherPath)));
			AddExpectedError(TEXT("must be instances of M_ViewFlowMenuOpaque"), EAutomationExpectedErrorFlags::Contains, 1);
			Director->Snap(TEXT("main"));
			Director->Apply();
		});
	});

	Describe("Menu lights", [this]()
	{
		BeforeEach([this]()
		{
			Asset->Defaults.Ease = EViewFlowEase::Linear;
			Asset->Defaults.CoverWindow = FVector2D(0.0, 1.0);
		});

		It("is off at cover 0 and at the authored intensity at cover 1", [this]()
		{
			UPointLightComponent* Light = SpawnLight(1500.f);
			Director->Snap(TEXT("gameplay"));
			TestNear(TEXT("cover 0"), Light->Intensity, 0.f);

			Director->Snap(TEXT("main"));
			TestNear(TEXT("cover 1"), Light->Intensity, 1500.f);
		});

		It("scales the authored intensity by the smoothstep of the cover during a transition", [this]()
		{
			UPointLightComponent* Light = SpawnLight(1000.f);
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));

			Director->Advance(0.5f);
			Director->Apply();
			TestNear(TEXT("cover at half the transition"), Director->GetCover(), 0.5f);
			TestNear(TEXT("intensity at cover 0.5"), Light->Intensity, 1000.f * ViewFlowMath::MenuLightWeight(0.5f, 0.2f, 0.9f));
			TestTrue(TEXT("between 0 and the authored intensity"), Light->Intensity > 100.f && Light->Intensity < 900.f);

			Director->Advance(0.125f);
			Director->Apply();
			TestNear(TEXT("intensity later"), Light->Intensity, 1000.f * ViewFlowMath::MenuLightWeight(Director->GetCover(), 0.2f, 0.9f));
		});

		It("follows the settings of the menu scene", [this]()
		{
			Asset->MenuScene.LightFadeCoverStart = 0.f;
			Asset->MenuScene.LightFadeCoverEnd = 0.5f;
			UPointLightComponent* Light = SpawnLight(800.f);
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Advance(0.5f);
			Director->Apply();
			TestNear(TEXT("cover 0.5 is fully on"), Light->Intensity, 800.f);
		});

		It("keeps the authored intensity across a fade to 0 and back", [this]()
		{
			UPointLightComponent* Light = SpawnLight(1200.f);
			Director->Snap(TEXT("main"));
			Director->Snap(TEXT("gameplay"));
			Director->Snap(TEXT("main"));
			TestNear(TEXT("restored"), Light->Intensity, 1200.f);
		});
	});

	Describe("Scene tint", [this]()
	{
		const FLinearColor Red = FLinearColor(1.f, 0.4f, 0.4f);

		BeforeEach([this, Red]()
		{
			Asset->Views[2].SceneTint = Red;
			Asset->Defaults.Ease = EViewFlowEase::CubicInOut;
		});

		It("takes the tint of the target view for Snap", [this, Red]()
		{
			Director->Snap(TEXT("ending"));
			TestTrue(TEXT("ending"), TintIs(Red));
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("main"), TintIs(FLinearColor::White));
		});

		It("blends by the eased progress during a transition and ends on the target tint", [this, Red]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("ending"));
			TestTrue(TEXT("start"), TintIs(FLinearColor::White));

			Director->Advance(0.25f);
			const float Eased = ViewFlowMath::Ease(EViewFlowEase::CubicInOut, 0.25f);
			TestTrue(TEXT("middle"), TintIs(FMath::Lerp(FLinearColor::White, Red, Eased)));

			StepToEnd();
			TestTrue(TEXT("arrival"), TintIs(Red));
		});
	});

	Describe("Menu level load", [this]()
	{
		It("loads the menu level only once the world has begun play, so the menu actors begin play", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Asset->MenuScene.Level = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Flow/L_Menu.L_Menu")));
			AddExpectedError(TEXT("No player start found"), EAutomationExpectedErrorFlags::Contains, 1);
			Director->DispatchBeginPlay();
			TestEqual(TEXT("no level while the world dispatches BeginPlay"), World->GetStreamingLevels().Num(), 0);

			World->SetBegunPlay(true);
			World->OnWorldBeginPlay.Broadcast();
			if (!TestEqual(TEXT("the menu level after OnWorldBeginPlay"), World->GetStreamingLevels().Num(), 1))
			{
				return;
			}
			const ULevel* MenuLevel = World->GetStreamingLevels()[0]->GetLoadedLevel();
			if (!TestNotNull(TEXT("loaded menu level"), MenuLevel))
			{
				return;
			}
			int32 LiveActors = 0;
			for (const AActor* Actor : MenuLevel->Actors)
			{
				if (IsValid(Actor) && !Actor->IsA<AWorldSettings>())
				{
					++LiveActors;
					TestTrue(*FString::Printf(TEXT("%s began play"), *Actor->GetName()), Actor->HasActorBegunPlay());
					TestFalse(*FString::Printf(TEXT("%s is not the editor stand-in"), *Actor->GetName()), Actor->IsA<AViewFlowSubjectPreview>());
				}
			}
			TestTrue(TEXT("the menu level has actors"), LiveActors > 0);
			World->SetBegunPlay(false);
		});
	});

	Describe("Boot", [this]()
	{
		It("stays inert when viewflow.BootToStart is 0", [this]()
		{
			BootToStart->Set(0, ECVF_SetByCode);
			Director->DispatchBeginPlay();
			TestFalse(TEXT("tick"), Director->IsActorTickEnabled());
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("no view"), Director->GetCurrentView().IsNone());
			TestTrue(TEXT("pawn untouched"), Pawn->ControlCalls.IsEmpty());
		});

		It("snaps to the Start View on the first tick with a subject when viewflow.BootToStart is 1", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->TestSubject = nullptr;
			Director->DispatchBeginPlay();
			TestTrue(TEXT("tick"), Director->IsActorTickEnabled());

			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("waits for the subject"), Director->GetCurrentView().IsNone());

			Director->TestSubject = Pawn;
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("Start View"), Director->GetCurrentView() == TEXT("main"));
			TestEqual(TEXT("cover"), Director->GetCover(), 1.f);
			TestTrue(TEXT("no events"), EventLog.IsEmpty());
			TestTrue(TEXT("subject taken over"), Pawn->ControlCalls == TArray<bool>({ true }));
		});

		It("is Inert when viewflow.BootToStart is 0", [this]()
		{
			BootToStart->Set(0, ECVF_SetByCode);
			Director->DispatchBeginPlay();
			TestTrue(TEXT("phase"), Director->GetPhase() == EViewFlowPhase::Inert);
		});

		It("is Inert when there is no Flow asset", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->Flow = nullptr;
			AddExpectedMessage(TEXT("has no Flow asset"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Director->DispatchBeginPlay();
			TestTrue(TEXT("phase"), Director->GetPhase() == EViewFlowPhase::Inert);
			TestFalse(TEXT("tick"), Director->IsActorTickEnabled());
		});

		It("says before BeginPlay whether it will run: viewflow.BootToStart on and a Flow asset set", [this]()
		{
			BootToStart->Set(0, ECVF_SetByCode);
			TestFalse(TEXT("BootToStart 0"), Director->WillRun());
			BootToStart->Set(1, ECVF_SetByCode);
			TestTrue(TEXT("BootToStart 1 with a Flow"), Director->WillRun());
			Director->Flow = nullptr;
			TestFalse(TEXT("BootToStart 1 without a Flow"), Director->WillRun());
		});

		It("is Starting after BeginPlay and InView after the first tick with a subject", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->DispatchBeginPlay();
			TestTrue(TEXT("Starting"), Director->GetPhase() == EViewFlowPhase::Starting);

			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("InView"), Director->GetPhase() == EViewFlowPhase::InView);
			TestTrue(TEXT("Start View"), Director->GetCurrentView() == TEXT("main"));
		});

		It("stays Starting and does not snap while there is no subject", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->TestSubject = nullptr;
			Director->DispatchBeginPlay();
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("Starting"), Director->GetPhase() == EViewFlowPhase::Starting);
			TestTrue(TEXT("no view"), Director->GetCurrentView().IsNone());
			TestTrue(TEXT("no control call"), Pawn->ControlCalls.IsEmpty());
		});

		It("keeps the phase Starting when commands arrive before the boot tick, and still boots later", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->DispatchBeginPlay();

			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("Snap view"), Director->GetCurrentView() == TEXT("gameplay"));
			TestTrue(TEXT("Snap keeps Starting"), Director->GetPhase() == EViewFlowPhase::Starting);

			TestTrue(TEXT("GoTo starts"), Director->GoTo(TEXT("ending")));
			TestTrue(TEXT("transitioning"), Director->IsTransitioning());
			TestTrue(TEXT("GoTo keeps Starting"), Director->GetPhase() == EViewFlowPhase::Starting);

			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("boot tick reaches InView"), Director->GetPhase() == EViewFlowPhase::InView);
			TestTrue(TEXT("boot snaps to the Start View"), Director->GetCurrentView() == TEXT("main"));
			TestFalse(TEXT("boot cancels the transition"), Director->IsTransitioning());
		});
	});

	Describe("Phase", [this]()
	{
		It("is Transitioning while a transition runs and InView after it ends or after Snap", [this]()
		{
			BootToStart->Set(1, ECVF_SetByCode);
			Director->DispatchBeginPlay();
			ViewFlowTest::StepFrame(*Director, 0.f);
			TestTrue(TEXT("InView"), Director->GetPhase() == EViewFlowPhase::InView);

			Director->GoTo(TEXT("gameplay"));
			TestTrue(TEXT("Transitioning"), Director->GetPhase() == EViewFlowPhase::Transitioning);
			StepToEnd();
			TestTrue(TEXT("InView at arrival"), Director->GetPhase() == EViewFlowPhase::InView);

			Director->GoTo(TEXT("ending"));
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("InView after Snap"), Director->GetPhase() == EViewFlowPhase::InView);
		});
	});

	Describe("GoTo result", [this]()
	{
		It("returns true when a transition starts and false when it is ignored", [this]()
		{
			TestFalse(TEXT("no current view"), Director->GoTo(TEXT("gameplay")));
			TestFalse(TEXT("no transition without a current view"), Director->IsTransitioning());

			Director->Snap(TEXT("main"));
			TestFalse(TEXT("unknown view"), Director->GoTo(TEXT("lobby")));
			TestTrue(TEXT("starts"), Director->GoTo(TEXT("gameplay")));
			TestFalse(TEXT("running transition"), Director->GoTo(TEXT("ending")));
		});
	});

	Describe("Settling on a view", [this]()
	{
		It("leaves the same state after Snap as after a transition to the same view", [this]()
		{
			Asset->Views[2].SceneTint = FLinearColor(1.f, 0.4f, 0.4f);
			AViewFlowTestPawn* OtherPawn = World->SpawnActor<AViewFlowTestPawn>();
			GiveMovableRoot(OtherPawn);
			AViewFlowTestDirector* Other = World->SpawnActor<AViewFlowTestDirector>();
			Other->Flow = Asset;
			Other->TestSubject = OtherPawn;

			Director->Snap(TEXT("gameplay"));
			Other->Snap(TEXT("gameplay"));

			Director->Snap(TEXT("ending"));
			Other->GoTo(TEXT("ending"));
			for (int32 Step = 0; Step < 40 && Other->IsTransitioning(); ++Step)
			{
				Other->Advance(0.0625f);
			}

			TestTrue(TEXT("current view"), Director->GetCurrentView() == Other->GetCurrentView());
			TestTrue(TEXT("target view"), Director->GetTargetView() == Other->GetTargetView());
			TestEqual(TEXT("transitioning"), Director->IsTransitioning(), Other->IsTransitioning());
			TestEqual(TEXT("cover"), Director->GetCover(), Other->GetCover());
			TestTrue(TEXT("scene tint"), Director->GetSceneTint().Equals(Other->GetSceneTint(), 1e-4f));
			TestTrue(TEXT("phase"), Director->GetPhase() == Other->GetPhase());
			TestTrue(TEXT("subject control calls"), Pawn->ControlCalls == OtherPawn->ControlCalls);
			TestTrue(TEXT("the ending view takes the subject"), Pawn->ControlCalls == TArray<bool>({ true }));
		});

		It("runs the Arrival events once and no further events after arrival", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));
			Director->Advance(5.f);
			Director->Advance(5.f);
			TestEqual(TEXT("Arrival"), CountEvents(TEXT("Arrival")), 1);
			TestEqual(TEXT("Start"), CountEvents(TEXT("Start")), 1);
			TestEqual(TEXT("CoverBoundary"), CountEvents(TEXT("CoverBoundary")), 1);
		});
	});

	Describe("Library", [this]()
	{
		It("returns false in a world without a director", [this]()
		{
			UWorld* EmptyWorld = UWorld::CreateWorld(EWorldType::Game, false);
			TestFalse(TEXT("no director"), UViewFlowLibrary::GoToView(EmptyWorld, TEXT("main")));
			EmptyWorld->DestroyWorld(false);
		});

		It("starts a transition on the world's director", [this]()
		{
			Director->Snap(TEXT("main"));
			TestTrue(TEXT("started"), UViewFlowLibrary::GoToView(World, TEXT("gameplay")));
			TestTrue(TEXT("transitioning"), Director->IsTransitioning());
		});
	});

	Describe("Frame and Apply", [this]()
	{
		It("ticks in TG_PostUpdateWork", [this]()
		{
			TestEqual(TEXT("tick group"), Director->PrimaryActorTick.TickGroup, TG_PostUpdateWork);
		});

		It("ticks the advance function in TG_PrePhysics", [this]()
		{
			TestEqual(TEXT("tick group"), Director->GetAdvanceTick().TickGroup, TG_PrePhysics);
			TestTrue(TEXT("can tick"), Director->GetAdvanceTick().bCanEverTick);
		});

		It("does not advance the transition when only Tick runs", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("gameplay"));

			Director->Tick(0.5f);
			TestEqual(TEXT("u after Tick"), Director->GetTransitionU(), 0.f);

			Director->TickAdvance(0.5f);
			TestEqual(TEXT("u after TickAdvance"), Director->GetTransitionU(), 0.5f);
		});

		It("disables both tick functions when the director is inert", [this]()
		{
			BootToStart->Set(0, ECVF_SetByCode);
			Director->DispatchBeginPlay();
			TestFalse(TEXT("primary tick"), Director->IsActorTickEnabled());
			TestFalse(TEXT("advance tick"), Director->GetAdvanceTick().IsTickFunctionEnabled());
		});

		It("advances the transition and updates the menu actors in one Tick", [this]()
		{
			AActor* MenuActor = World->SpawnActor<AActor>();
			Director->TestMenuActors.Add(MenuActor);
			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("hidden at cover 0"), MenuActor->IsHidden());
			Director->GoTo(TEXT("main"));

			ViewFlowTest::StepFrame(*Director, 0.5f);
			TestEqual(TEXT("advanced"), Director->GetTransitionU(), 0.5f);
			TestFalse(TEXT("applied"), MenuActor->IsHidden());
		});

		It("changes the menu actors at Apply and not at Advance", [this]()
		{
			AActor* MenuActor = World->SpawnActor<AActor>();
			Director->TestMenuActors.Add(MenuActor);
			Director->Snap(TEXT("gameplay"));
			Director->GoTo(TEXT("main"));

			Director->Advance(0.5f);
			TestEqual(TEXT("the cover moved"), Director->GetCover(), 0.5f);
			TestTrue(TEXT("still hidden after Advance"), MenuActor->IsHidden());

			Director->Apply();
			TestFalse(TEXT("shown after Apply"), MenuActor->IsHidden());
		});

		It("computes the frame state with ViewFlowMath during a transition", [this]()
		{
			const FLinearColor Red(1.f, 0.4f, 0.4f);
			Asset->Views[2].SceneTint = Red;
			Asset->Defaults.Ease = EViewFlowEase::CubicInOut;
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("ending"));

			TestTrue(TEXT("From"), Director->GetFrameState().From == TEXT("main"));
			TestTrue(TEXT("To"), Director->GetFrameState().To == TEXT("ending"));

			Director->Advance(0.25f);
			const float U = 0.25f;
			const float Eased = ViewFlowMath::Ease(EViewFlowEase::CubicInOut, U);
			const FViewFlowFrameState& State = Director->GetFrameState();
			TestEqual(TEXT("U"), State.U, U);
			TestEqual(TEXT("Eased"), State.Eased, Eased);
			TestEqual(TEXT("Cover"), State.Cover, ViewFlowMath::CoverAt(1.f, 0.f, U, FVector2D(0.25, 0.75)));
			TestTrue(TEXT("SceneTint"), State.SceneTint.Equals(FMath::Lerp(FLinearColor::White, Red, Eased), 1e-4f));
			TestTrue(TEXT("From stays the current view"), State.From == Director->GetCurrentView());
			TestTrue(TEXT("To stays the pending view"), State.To == Director->GetTargetView());
		});

		It("sets From and To to the view after Snap", [this]()
		{
			Director->Snap(TEXT("gameplay"));
			TestTrue(TEXT("From"), Director->GetFrameState().From == TEXT("gameplay"));
			TestTrue(TEXT("To"), Director->GetFrameState().To == TEXT("gameplay"));
		});
	});
}

#endif
