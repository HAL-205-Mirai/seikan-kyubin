#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowMenuSceneSpec, "ViewFlow.MenuScene",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	FViewFlowMenuScene SceneFor(const TCHAR* LevelPath) const
	{
		FViewFlowMenuScene Settings;
		Settings.Level = TSoftObjectPtr<UWorld>(FSoftObjectPath(LevelPath));
		return Settings;
	}

END_DEFINE_SPEC(FViewFlowMenuSceneSpec)

void FViewFlowMenuSceneSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		World->InitializeActorsForPlay(FURL());
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("Load", [this]()
	{
		It("loads the menu level and finds its actors", [this]()
		{
			FViewFlowMenuSceneInstance Scene;
			TestTrue(TEXT("loaded"), Scene.Load(World, SceneFor(TEXT("/Game/Flow/L_Menu.L_Menu")), FTransform::Identity));
			TArray<AActor*> Actors;
			Scene.CollectActors(Actors);
			TestTrue(TEXT("the menu level has actors"), Actors.Num() > 0);
		});

		It("reports a level that did not load", [this]()
		{
			FViewFlowMenuSceneInstance Scene;
			AddExpectedError(TEXT("L_NoSuchMenu"), EAutomationExpectedErrorFlags::Contains, -1);
			TestFalse(TEXT("loaded"), Scene.Load(World, SceneFor(TEXT("/Game/Flow/L_NoSuchMenu.L_NoSuchMenu")), FTransform::Identity));
			TArray<AActor*> Actors;
			Scene.CollectActors(Actors);
			TestEqual(TEXT("no actors"), Actors.Num(), 0);
		});
	});
}

#endif
