#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "InputCoreTypes.h"
#include "Components/Overlay.h"
#include "Components/RetainerBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/OverlaySlot.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowUISpec, "ViewFlow.UI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowAsset* Asset = nullptr;
	AViewFlowTestDirector* Director = nullptr;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
	TStrongObjectPtr<UViewFlowTestUISubsystem> UI;

	UViewFlowTestPanel* FocusPanel = nullptr;

	UViewFlowTestPanel* FindTestPanel(const TSubclassOf<UViewFlowRevealPanel> PanelClass) const
	{
		return Cast<UViewFlowTestPanel>(UI->FindPanel(PanelClass));
	}

	static FViewFlowPanelCue MakeCue(const EViewFlowCueType Type, const EViewFlowCueSide Side, const float StartSec, const float DurationSec)
	{
		FViewFlowPanelCue Cue;
		Cue.Type = Type;
		Cue.Side = Side;
		Cue.StartSec = StartSec;
		Cue.DurationSec = DurationSec;
		return Cue;
	}

	/** Settles on From, then runs To in four quarter-second steps of a one second transition, applying after each. */
	void RunTransition(const TCHAR* From, const TCHAR* To) const
	{
		Director->Snap(FName(From));
		Director->Apply();
		Director->GoTo(FName(To));
		for (int32 Step = 0; Step < 4; ++Step)
		{
			Director->Advance(0.25f);
			Director->Apply();
		}
	}

	void AdvanceAndApply(const float DeltaSeconds) const
	{
		Director->Advance(DeltaSeconds);
		Director->Apply();
	}

	void ExpectLastReveal(const UViewFlowTestRevealable* Widget, const TCHAR* Label, const float Progress, const bool bInteractive)
	{
		if (!TestNotNull(TEXT("widget"), Widget) || !TestTrue(TEXT("widget was driven"), Widget->RevealCalls.Num() > 0))
		{
			return;
		}
		TestEqual(*FString::Printf(TEXT("%s: reveal"), Label), Widget->RevealCalls.Last().Progress, Progress);
		TestEqual(*FString::Printf(TEXT("%s: interactive"), Label), Widget->RevealCalls.Last().bInteractive, bInteractive);
	}

	/** The first progress values the panel received, in order. */
	void ExpectProgress(const UViewFlowTestPanel* Panel, const TArray<float>& Expected)
	{
		if (!TestNotNull(TEXT("panel"), Panel) || !TestTrue(TEXT("enough calls"), Panel->RevealCalls.Num() >= Expected.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Expected.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("progress %d"), Index), Panel->RevealCalls[Index].Progress, Expected[Index]);
		}
	}

	UWidget* FindStageWidget(const TCHAR* Name) const
	{
		const UViewFlowStageWidget* Stage = UI->GetStage();
		return Stage ? Stage->WidgetTree->FindWidget(FName(Name)) : nullptr;
	}

	/** The layers as the stage shows them after the last frame. */
	void ExpectLayers(const TCHAR* Label, const bool bRetain, const bool bMenuShown, const bool bWorldShown)
	{
		const URetainerBox* MenuLayer = Cast<URetainerBox>(FindStageWidget(TEXT("MenuLayer")));
		const URetainerBox* WorldLayer = Cast<URetainerBox>(FindStageWidget(TEXT("WorldLayer")));
		if (!TestNotNull(TEXT("menu layer"), MenuLayer) || !TestNotNull(TEXT("world layer"), WorldLayer))
		{
			return;
		}
		TestEqual(*FString::Printf(TEXT("%s: menu retain"), Label), MenuLayer->IsRetainRendering(), bRetain);
		TestEqual(*FString::Printf(TEXT("%s: world retain"), Label), WorldLayer->IsRetainRendering(), bRetain);
		TestEqual(*FString::Printf(TEXT("%s: menu shown"), Label), MenuLayer->GetVisibility() != ESlateVisibility::Collapsed, bMenuShown);
		TestEqual(*FString::Printf(TEXT("%s: world shown"), Label), WorldLayer->GetVisibility() != ESlateVisibility::Collapsed, bWorldShown);
	}

END_DEFINE_SPEC(FViewFlowUISpec)

void FViewFlowUISpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		World->InitializeActorsForPlay(FURL());

		Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		Asset->Views = {
			ViewFlowTest::MakeView(TEXT("main"), TEXT("gameplay"), 1.f),
			ViewFlowTest::MakeView(TEXT("gameplay"), TEXT("ending"), 0.f),
			ViewFlowTest::MakeView(TEXT("ending"), TEXT("main"), 0.f),
		};
		Asset->Views[0].Panel = UViewFlowTestPanel::StaticClass();
		Asset->Views[2].Panel = UViewFlowTestPanelOther::StaticClass();
		Asset->Views[2].Cover = 1.f;
		Asset->StartView = TEXT("main");
		Asset->Defaults.DurationSec = 1.f;
		Asset->Defaults.Ease = EViewFlowEase::Linear;

		Director = World->SpawnActor<AViewFlowTestDirector>();
		Director->Flow = Asset;

		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		UI.Reset(NewObject<UViewFlowTestUISubsystem>(LocalPlayer.Get()));
		UI->TestWorld = World;
		UI->AttachDirector(*Director);
	});

	AfterEach([this]()
	{
		if (UI)
		{
			UI->Deinitialize();
		}
		UI.Reset();
		LocalPlayer.Reset();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Director = nullptr;
		Asset = nullptr;
	});

	Describe("Settings", [this]()
	{
		It("defaults to the plugin's stage, a 1920 x 1080 design size and z order 10", [this]()
		{
			const UViewFlowSettings* Settings = GetDefault<UViewFlowSettings>();
			TestEqual(TEXT("stage class"), Settings->StageClass.ToSoftObjectPath().ToString(), FString(TEXT("/ViewFlow/WBP_ViewFlowStage.WBP_ViewFlowStage_C")));
			TestEqual(TEXT("design size"), Settings->DesignSize, FIntPoint(1920, 1080));
			TestEqual(TEXT("z order"), Settings->ViewportZOrder, 10);
		});
	});

	Describe("Stage", [this]()
	{
		It("creates the stage once", [this]()
		{
			UViewFlowStageWidget* First = UI->GetOrCreateStage();
			TestNotNull(TEXT("stage"), First);
			TestTrue(TEXT("same stage"), UI->GetOrCreateStage() == First);
			TestEqual(TEXT("creations"), UI->StageCreations, 1);
		});

		It("puts a panel into the menu panel slot and fills it", [this]()
		{
			UUserWidget* Panel = UI->ShowPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("panel"), Panel))
			{
				return;
			}
			const UOverlay* PanelSlot = Cast<UOverlay>(FindStageWidget(TEXT("MenuPanelSlot")));
			TestTrue(TEXT("parent"), PanelSlot && Panel->GetParent() == PanelSlot);
			const UOverlaySlot* Slot = Cast<UOverlaySlot>(Panel->Slot);
			if (TestNotNull(TEXT("slot"), Slot))
			{
				TestTrue(TEXT("fills horizontally"), Slot->GetHorizontalAlignment() == HAlign_Fill);
				TestTrue(TEXT("fills vertically"), Slot->GetVerticalAlignment() == VAlign_Fill);
			}
		});

		It("keeps one panel per class", [this]()
		{
			UUserWidget* First = UI->ShowPanel(UViewFlowTestPanel::StaticClass());
			TestTrue(TEXT("same class"), UI->ShowPanel(UViewFlowTestPanel::StaticClass()) == First);
			TestTrue(TEXT("other class"), UI->ShowPanel(UViewFlowTestPanelOther::StaticClass()) != First);
			TestTrue(TEXT("found"), UI->FindPanel(UViewFlowTestPanel::StaticClass()) == First);
		});

		It("removes the stage and the panels when the director ends play", [this]()
		{
			Director->DispatchBeginPlay();
			Director->Snap(TEXT("main"));
			Director->Apply();
			UUserWidget* Panel = UI->FindPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("panel before"), Panel))
			{
				return;
			}

			Director->EndPlayForTest();
			TestNull(TEXT("stage"), UI->GetStage());
			TestNull(TEXT("panel"), UI->FindPanel(UViewFlowTestPanel::StaticClass()));
			TestNull(TEXT("panel parent"), Panel->GetParent());
		});
	});

	Describe("Iris ring", [this]()
	{
		It("draws the edge bands with a dynamic instance of the edge material", [this]()
		{
			UViewFlowStageWidget* Stage = UI->GetOrCreateStage();
			const UImage* Ring = Cast<UImage>(FindStageWidget(TEXT("IrisRing")));
			if (!TestNotNull(TEXT("stage"), Stage) || !TestNotNull(TEXT("ring"), Ring))
			{
				return;
			}
			const UMaterialInstanceDynamic* Instance = Cast<UMaterialInstanceDynamic>(Ring->GetBrush().GetResourceObject());
			if (!TestNotNull(TEXT("dynamic instance"), Instance))
			{
				return;
			}
			TestEqual(TEXT("parent"), Instance->Parent ? Instance->Parent->GetPathName() : FString(), FString(TEXT("/ViewFlow/M_ViewFlowIrisEdge.M_ViewFlowIrisEdge")));
		});

		It("is hidden until the first frame draws it", [this]()
		{
			UViewFlowStageWidget* Stage = UI->GetOrCreateStage();
			const UImage* Ring = Cast<UImage>(FindStageWidget(TEXT("IrisRing")));
			if (TestNotNull(TEXT("stage"), Stage) && TestNotNull(TEXT("ring"), Ring))
			{
				TestTrue(TEXT("hidden"), Ring->GetVisibility() == ESlateVisibility::Collapsed);
			}
		});

		It("shows on SetIris(true) and hides on SetIris(false)", [this]()
		{
			UViewFlowStageWidget* Stage = UI->GetOrCreateStage();
			const UImage* Ring = Cast<UImage>(FindStageWidget(TEXT("IrisRing")));
			if (!TestNotNull(TEXT("stage"), Stage) || !TestNotNull(TEXT("ring"), Ring))
			{
				return;
			}
			Stage->SetIris(true);
			TestTrue(TEXT("visible"), Ring->GetVisibility() == ESlateVisibility::HitTestInvisible);
			Stage->SetIris(false);
			TestTrue(TEXT("hidden"), Ring->GetVisibility() == ESlateVisibility::Collapsed);
		});

		It("shows only while the cover is between 0 and 1", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Apply();
			const UImage* Ring = Cast<UImage>(FindStageWidget(TEXT("IrisRing")));
			if (!TestNotNull(TEXT("ring"), Ring))
			{
				return;
			}
			TestTrue(TEXT("hidden at cover 1"), Ring->GetVisibility() == ESlateVisibility::Collapsed);

			Director->GoTo(TEXT("gameplay"));
			Director->Advance(0.5f);
			Director->Apply();
			TestTrue(TEXT("visible at cover 0.5"), Ring->GetVisibility() == ESlateVisibility::HitTestInvisible);

			Director->Advance(0.5f);
			Director->Apply();
			TestTrue(TEXT("hidden at cover 0"), Ring->GetVisibility() == ESlateVisibility::Collapsed);
		});
	});

	Describe("Panel progress", [this]()
	{
		It("hides every panel but the current view's when no transition runs", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->Snap(TEXT("ending"));
			Director->Apply();
			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			const UViewFlowTestPanel* EndingPanel = FindTestPanel(UViewFlowTestPanelOther::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestNotNull(TEXT("ending panel"), EndingPanel))
			{
				return;
			}
			TestEqual(TEXT("main"), MainPanel->RevealCalls.Last().Progress, 0.f);
			TestEqual(TEXT("ending"), EndingPanel->RevealCalls.Last().Progress, 1.f);
		});

		It("follows the reveal cues linearly, each side by its own cue", [this]()
		{
			FViewFlowTransition& Rule = Asset->Transitions.AddDefaulted_GetRef();
			Rule.From = TEXT("main");
			Rule.To = TEXT("ending");
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealOut, EViewFlowCueSide::FromPanel, 0.f, 0.5f));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealIn, EViewFlowCueSide::ToPanel, 0.5f, 0.5f));
			RunTransition(TEXT("main"), TEXT("ending"));

			ExpectProgress(FindTestPanel(UViewFlowTestPanel::StaticClass()), {1.f, 0.5f, 0.f, 0.f, 0.f});
			ExpectProgress(FindTestPanel(UViewFlowTestPanelOther::StaticClass()), {0.5f, 1.f});
		});

		It("follows the panel windows of the defaults where a transition has no cue", [this]()
		{
			Asset->Defaults.PanelOutWindow = FVector2D(0.0, 0.5);
			Asset->Defaults.PanelInWindow = FVector2D(0.5, 1.0);
			RunTransition(TEXT("main"), TEXT("ending"));

			ExpectProgress(FindTestPanel(UViewFlowTestPanel::StaticClass()), {1.f, 0.5f, 0.f, 0.f, 0.f});
			ExpectProgress(FindTestPanel(UViewFlowTestPanelOther::StaticClass()), {0.5f, 1.f});
		});

		It("keeps a panel class that both views use at 1 and interactive during a transition that keeps the cover", [this]()
		{
			Asset->Views[2].Panel = UViewFlowTestPanel::StaticClass();
			RunTransition(TEXT("main"), TEXT("ending"));

			const UViewFlowTestPanel* SharedPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("shared panel"), SharedPanel) || !TestEqual(TEXT("calls"), SharedPanel->RevealCalls.Num(), 5))
			{
				return;
			}
			for (int32 Index = 0; Index < 5; ++Index)
			{
				TestEqual(*FString::Printf(TEXT("progress %d"), Index), SharedPanel->RevealCalls[Index].Progress, 1.f);
			}
			TestTrue(TEXT("interactive during"), SharedPanel->RevealCalls[2].bInteractive);
			TestTrue(TEXT("interactive after"), SharedPanel->RevealCalls[4].bInteractive);
		});

		It("hands the interaction to the end panel and takes it from the start panel during a transition that keeps the cover", [this]()
		{
			RunTransition(TEXT("main"), TEXT("ending"));

			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			const UViewFlowTestPanel* EndingPanel = FindTestPanel(UViewFlowTestPanelOther::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestNotNull(TEXT("ending panel"), EndingPanel) || !TestTrue(TEXT("enough calls"), MainPanel->RevealCalls.Num() >= 4 && EndingPanel->RevealCalls.Num() >= 3))
			{
				return;
			}
			TestFalse(TEXT("start panel during"), MainPanel->RevealCalls[2].bInteractive);
			TestTrue(TEXT("end panel during"), EndingPanel->RevealCalls[2].bInteractive);
		});

		It("keeps the start panel not interactive during a transition that changes the cover", [this]()
		{
			Asset->Views[1].Panel = UViewFlowTestPanelWorld::StaticClass();
			RunTransition(TEXT("main"), TEXT("gameplay"));

			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestTrue(TEXT("enough calls"), MainPanel->RevealCalls.Num() >= 4))
			{
				return;
			}
			TestFalse(TEXT("start panel during"), MainPanel->RevealCalls[2].bInteractive);
		});
	});

	Describe("Layers", [this]()
	{
		It("sets the layers by the cover: retained and both shown only between 0 and 1", [this]()
		{
			UI->GetOrCreateStage();
			Director->Snap(TEXT("main"));
			Director->Apply();
			ExpectLayers(TEXT("cover 1"), false, true, false);

			Director->GoTo(TEXT("gameplay"));
			Director->Advance(0.5f);
			Director->Apply();
			ExpectLayers(TEXT("cover 0.5"), true, true, true);

			Director->Advance(0.5f);
			Director->Apply();
			ExpectLayers(TEXT("cover 0"), false, false, true);
		});

		It("keeps the layers off retained rendering through a transition between covered views", [this]()
		{
			UI->GetOrCreateStage();
			RunTransition(TEXT("main"), TEXT("ending"));
			ExpectLayers(TEXT("ending"), false, true, false);
		});

		It("puts a panel in the menu layer at cover 1 and in the world layer at cover 0", [this]()
		{
			Asset->Views[1].Panel = UViewFlowTestPanelWorld::StaticClass();
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->Snap(TEXT("gameplay"));
			Director->Apply();
			const UUserWidget* MenuPanel = UI->FindPanel(UViewFlowTestPanel::StaticClass());
			const UUserWidget* WorldPanel = UI->FindPanel(UViewFlowTestPanelWorld::StaticClass());
			if (!TestNotNull(TEXT("menu panel"), MenuPanel) || !TestNotNull(TEXT("world panel"), WorldPanel))
			{
				return;
			}
			TestTrue(TEXT("menu parent"), MenuPanel->GetParent() == FindStageWidget(TEXT("MenuPanelSlot")));
			TestTrue(TEXT("world parent"), WorldPanel->GetParent() == FindStageWidget(TEXT("WorldPanelSlot")));
		});

		It("masks each layer with the iris material, outside for the menu layer and inside for the world layer", [this]()
		{
			UI->GetOrCreateStage();
			const FName Side(TEXT("Side"));
			const TCHAR* Names[] = {TEXT("MenuLayer"), TEXT("WorldLayer")};
			const float Expected[] = {1.f, 0.f};
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const URetainerBox* Layer = Cast<URetainerBox>(FindStageWidget(Names[Index]));
				const UMaterialInstanceDynamic* Effect = Layer ? Cast<UMaterialInstanceDynamic>(Layer->GetEffectMaterialInterface()) : nullptr;
				if (!TestNotNull(Names[Index], Effect))
				{
					continue;
				}
				TestEqual(*FString::Printf(TEXT("%s material"), Names[Index]), Effect->GetMaterial()->GetPathName(), FString(TEXT("/ViewFlow/M_ViewFlowUIIris.M_ViewFlowUIIris")));
				float Value = -1.f;
				Effect->GetScalarParameterValue(Side, Value);
				TestEqual(*FString::Printf(TEXT("%s side"), Names[Index]), Value, Expected[Index]);
			}
		});
	});

	Describe("Iris active", [this]()
	{
		It("tells the driven widgets once when the iris starts and once when it ends", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->GoTo(TEXT("gameplay"));
			for (int32 Step = 0; Step < 10; ++Step)
			{
				Director->Advance(0.1f);
				Director->Apply();
			}

			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel))
			{
				return;
			}
			TestEqual(TEXT("panel calls"), MainPanel->IrisActiveCalls, TArray<bool>({true, false}));
			TestEqual(TEXT("widget calls"), Hud->IrisActiveCalls, TArray<bool>({true, false}));
		});

		It("does not tell the widgets about a transition that keeps the cover", [this]()
		{
			RunTransition(TEXT("main"), TEXT("ending"));
			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (TestNotNull(TEXT("main panel"), MainPanel))
			{
				TestEqual(TEXT("calls"), MainPanel->IrisActiveCalls.Num(), 0);
			}
		});
	});

	Describe("Cover change", [this]()
	{
		BeforeEach([this]()
		{
			Asset->Views[1].Panel = UViewFlowTestPanelWorld::StaticClass();
		});

		It("keeps both panels at 1 during the transition, not interactive, and hides the start panel after it", [this]()
		{
			RunTransition(TEXT("main"), TEXT("gameplay"));

			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			const UViewFlowTestPanel* WorldPanel = FindTestPanel(UViewFlowTestPanelWorld::StaticClass());
			ExpectProgress(MainPanel, {1.f, 1.f, 1.f, 1.f, 0.f});
			ExpectProgress(WorldPanel, {1.f, 1.f, 1.f, 1.f});
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestNotNull(TEXT("world panel"), WorldPanel) || WorldPanel->RevealCalls.Num() < 4)
			{
				return;
			}
			for (int32 Index = 1; Index < 5; ++Index)
			{
				TestFalse(*FString::Printf(TEXT("main interactive %d"), Index), MainPanel->RevealCalls[Index].bInteractive);
			}
			for (int32 Index = 0; Index < 3; ++Index)
			{
				TestFalse(*FString::Printf(TEXT("world interactive %d"), Index), WorldPanel->RevealCalls[Index].bInteractive);
			}
			TestTrue(TEXT("world interactive after"), WorldPanel->RevealCalls[3].bInteractive);
		});

		It("ignores the cues and the windows of the transition", [this]()
		{
			Asset->Defaults.PanelOutWindow = FVector2D(0.0, 0.5);
			FViewFlowTransition& Rule = Asset->Transitions.AddDefaulted_GetRef();
			Rule.From = TEXT("main");
			Rule.To = TEXT("gameplay");
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealOut, EViewFlowCueSide::FromPanel, 0.f, 0.5f));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::ToPanel, 0.f, 1.f));
			RunTransition(TEXT("main"), TEXT("gameplay"));

			const UViewFlowTestPanel* WorldPanel = FindTestPanel(UViewFlowTestPanelWorld::StaticClass());
			ExpectProgress(FindTestPanel(UViewFlowTestPanel::StaticClass()), {1.f, 1.f, 1.f, 1.f, 0.f});
			if (TestNotNull(TEXT("world panel"), WorldPanel))
			{
				TestEqual(TEXT("fill calls"), WorldPanel->FillCalls.Num(), 0);
			}
		});
	});

	Describe("Focus keep", [this]()
	{
		BeforeEach([this]()
		{
			FocusPanel = Cast<UViewFlowTestPanel>(UI->ShowPanel(UViewFlowTestPanel::StaticClass()));
			FocusPanel->TestDefaultFocus = NewObject<UImage>(FocusPanel);
			IViewFlowRevealable::Execute_SetFlowReveal(FocusPanel, 1.f, true);
			FocusPanel->FocusedWidgets.Reset();
		});

		It("restores the focus of an interactive panel on a gamepad key", [this]()
		{
			UI->HandleKeyDown(EKeys::Gamepad_FaceButton_Bottom);
			TestEqual(TEXT("focus calls"), FocusPanel->FocusedWidgets.Num(), 1);
		});

		It("does not restore the focus on a keyboard or mouse key", [this]()
		{
			UI->HandleKeyDown(EKeys::SpaceBar);
			UI->HandleKeyDown(EKeys::LeftMouseButton);
			TestEqual(TEXT("focus calls"), FocusPanel->FocusedWidgets.Num(), 0);
		});

		It("does nothing for a panel that is not interactive", [this]()
		{
			IViewFlowRevealable::Execute_SetFlowReveal(FocusPanel, 1.f, false);
			UI->HandleKeyDown(EKeys::Gamepad_FaceButton_Bottom);
			TestEqual(TEXT("focus calls"), FocusPanel->FocusedWidgets.Num(), 0);
		});
	});

	Describe("Fill cues", [this]()
	{
		It("fills the side's panel by the cue and sets 0 when the transition completes", [this]()
		{
			FViewFlowTransition& Rule = Asset->Transitions.AddDefaulted_GetRef();
			Rule.From = TEXT("main");
			Rule.To = TEXT("ending");
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::ToPanel, 0.f, 1.f));
			Rule.PanelCues.Last().Target = TEXT("Bar");
			RunTransition(TEXT("main"), TEXT("ending"));

			const UViewFlowTestPanel* EndingPanel = FindTestPanel(UViewFlowTestPanelOther::StaticClass());
			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (!TestNotNull(TEXT("ending panel"), EndingPanel) || !TestNotNull(TEXT("main panel"), MainPanel))
			{
				return;
			}
			const TArray<float> Expected = {0.25f, 0.5f, 0.75f, 0.f};
			if (!TestEqual(TEXT("fill calls"), EndingPanel->FillCalls.Num(), Expected.Num()))
			{
				return;
			}
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("target %d"), Index), EndingPanel->FillCalls[Index].Target, FName(TEXT("Bar")));
				TestEqual(*FString::Printf(TEXT("progress %d"), Index), EndingPanel->FillCalls[Index].Progress, Expected[Index]);
			}
			TestEqual(TEXT("other side not filled"), MainPanel->FillCalls.Num(), 0);
		});
	});

	Describe("Existing widget", [this]()
	{
		It("drives a widget of the view's class that implements the interface, by the same rule", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			Asset->Views[1].Cover = 1.f;
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->GoTo(TEXT("gameplay"));
			for (int32 Step = 0; Step < 4; ++Step)
			{
				Director->Advance(0.25f);
				Director->Apply();
			}

			const TArray<float> Progress = {0.f, 0.25f, 0.5f, 0.75f, 1.f};
			if (!TestEqual(TEXT("calls"), Hud->RevealCalls.Num(), Progress.Num()))
			{
				return;
			}
			for (int32 Index = 0; Index < Progress.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("progress %d"), Index), Hud->RevealCalls[Index].Progress, Progress[Index]);
				TestEqual(*FString::Printf(TEXT("interactive %d"), Index), Hud->RevealCalls[Index].bInteractive, Index > 0);
			}
		});

		It("fills an existing widget on the side of the cue", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			Asset->Views[1].Cover = 1.f;
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			FViewFlowTransition& Rule = Asset->Transitions.AddDefaulted_GetRef();
			Rule.From = TEXT("main");
			Rule.To = TEXT("gameplay");
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::ToPanel, 0.f, 1.f));
			Rule.PanelCues.Last().Target = TEXT("Health");
			RunTransition(TEXT("main"), TEXT("gameplay"));

			if (!TestEqual(TEXT("fills"), Hud->FillCalls.Num(), 4))
			{
				return;
			}
			TestEqual(TEXT("last fill"), Hud->FillCalls.Last().Progress, 0.f);
		});

		It("skips a class with no widget and still drives the panels", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			Asset->Views[1].Cover = 1.f;
			RunTransition(TEXT("main"), TEXT("gameplay"));
			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			if (TestNotNull(TEXT("main panel"), MainPanel) && TestTrue(TEXT("driven"), MainPanel->RevealCalls.Num() > 0))
			{
				TestEqual(TEXT("main panel hidden at the end"), MainPanel->RevealCalls.Last().Progress, 0.f);
			}
		});

		It("hides the widget of a cover 0 view while the cover is 1 and shows it once the world layer shows", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			Director->Snap(TEXT("main"));
			Director->Apply();
			ExpectLastReveal(Hud, TEXT("in main"), 0.f, false);
			Director->GoTo(TEXT("gameplay"));

			AdvanceAndApply(0.1f);
			ExpectLastReveal(Hud, TEXT("cover still 1"), 0.f, false);
			AdvanceAndApply(0.4f);
			ExpectLastReveal(Hud, TEXT("iris opening"), 1.f, false);
			AdvanceAndApply(0.6f);
			ExpectLastReveal(Hud, TEXT("in gameplay"), 1.f, true);
		});

		It("hides the widget of a cover 0 view once the closing iris has covered the world layer", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			Director->Snap(TEXT("gameplay"));
			Director->Apply();
			ExpectLastReveal(Hud, TEXT("in gameplay"), 1.f, true);
			Director->GoTo(TEXT("ending"));

			AdvanceAndApply(0.4f);
			ExpectLastReveal(Hud, TEXT("iris closing"), 1.f, false);
			AdvanceAndApply(0.5f);
			ExpectLastReveal(Hud, TEXT("cover back at 1"), 0.f, false);
			AdvanceAndApply(0.6f);
			ExpectLastReveal(Hud, TEXT("in ending"), 0.f, false);
		});

		It("keeps a class that views of both layers name shown through the whole transition", [this]()
		{
			Asset->Views[0].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			UViewFlowTestRevealable* Hud = CreateWidget<UViewFlowTestRevealable>(World);
			Director->Snap(TEXT("main"));
			Director->Apply();
			ExpectLastReveal(Hud, TEXT("in main"), 1.f, true);
			Director->GoTo(TEXT("gameplay"));

			AdvanceAndApply(0.1f);
			ExpectLastReveal(Hud, TEXT("cover still 1"), 1.f, false);
			AdvanceAndApply(1.f);
			ExpectLastReveal(Hud, TEXT("in gameplay"), 1.f, true);
		});
	});

	Describe("Frames", [this]()
	{
		It("broadcasts OnFrameApplied once per Apply", [this]()
		{
			int32 Broadcasts = 0;
			Director->OnFrameApplied.AddLambda([&Broadcasts]() { ++Broadcasts; });
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->Apply();
			TestEqual(TEXT("broadcasts"), Broadcasts, 2);
		});

		It("fades the start panel out and the end panel in, interactive from the start of the transition", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Apply();
			Director->GoTo(TEXT("ending"));
			for (int32 Step = 0; Step < 4; ++Step)
			{
				Director->Advance(0.25f);
				Director->Apply();
			}

			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			const UViewFlowTestPanel* EndingPanel = FindTestPanel(UViewFlowTestPanelOther::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestNotNull(TEXT("ending panel"), EndingPanel))
			{
				return;
			}
			const TArray<float> MainProgress = {1.f, 0.75f, 0.5f, 0.25f, 0.f};
			const TArray<float> EndingProgress = {0.25f, 0.5f, 0.75f, 1.f};
			if (!TestEqual(TEXT("main calls"), MainPanel->RevealCalls.Num(), MainProgress.Num()) || !TestEqual(TEXT("ending calls"), EndingPanel->RevealCalls.Num(), EndingProgress.Num()))
			{
				return;
			}
			for (int32 Index = 0; Index < MainProgress.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("main progress %d"), Index), MainPanel->RevealCalls[Index].Progress, MainProgress[Index]);
				TestEqual(*FString::Printf(TEXT("main interactive %d"), Index), MainPanel->RevealCalls[Index].bInteractive, Index == 0);
			}
			for (int32 Index = 0; Index < EndingProgress.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("ending progress %d"), Index), EndingPanel->RevealCalls[Index].Progress, EndingProgress[Index]);
				TestEqual(*FString::Printf(TEXT("ending interactive %d"), Index), EndingPanel->RevealCalls[Index].bInteractive, true);
			}
		});

		It("shows the panel of the view Snap settles on and hides the other", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->Apply();
			TestNull(TEXT("ending panel not created yet"), UI->FindPanel(UViewFlowTestPanelOther::StaticClass()));

			Director->Snap(TEXT("ending"));
			Director->Apply();
			const UViewFlowTestPanel* MainPanel = FindTestPanel(UViewFlowTestPanel::StaticClass());
			const UViewFlowTestPanel* EndingPanel = FindTestPanel(UViewFlowTestPanelOther::StaticClass());
			if (!TestNotNull(TEXT("main panel"), MainPanel) || !TestNotNull(TEXT("ending panel"), EndingPanel))
			{
				return;
			}
			TestEqual(TEXT("main progress"), MainPanel->RevealCalls.Last().Progress, 0.f);
			TestFalse(TEXT("main interactive"), MainPanel->RevealCalls.Last().bInteractive);
			TestEqual(TEXT("ending progress"), EndingPanel->RevealCalls.Last().Progress, 1.f);
			TestTrue(TEXT("ending interactive"), EndingPanel->RevealCalls.Last().bInteractive);
		});

		It("creates no stage for a view without a panel", [this]()
		{
			Director->Snap(TEXT("gameplay"));
			Director->Apply();
			TestEqual(TEXT("stage creations"), UI->StageCreations, 0);
		});

		It("creates a panel only once its progress is above 0", [this]()
		{
			Director->Snap(TEXT("main"));
			Director->GoTo(TEXT("ending"));
			Director->Apply();
			TestNull(TEXT("panel at progress 0"), UI->FindPanel(UViewFlowTestPanelOther::StaticClass()));

			Director->Advance(0.25f);
			Director->Apply();
			TestNotNull(TEXT("panel once visible"), UI->FindPanel(UViewFlowTestPanelOther::StaticClass()));
		});
	});
}

#endif
