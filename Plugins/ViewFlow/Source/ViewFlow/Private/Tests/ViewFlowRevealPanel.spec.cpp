#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "ViewFlowTestDoubles.h"
#include "ViewFlowTiltBox.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowRevealPanelSpec, "ViewFlow.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowTestPanel* Panel = nullptr;
	UImage* DefaultWidget = nullptr;
	UImage* LastWidget = nullptr;

	void Reveal(const float Progress, const bool bInteractive) const
	{
		IViewFlowRevealable::Execute_SetFlowReveal(Panel, Progress, bInteractive);
	}

END_DEFINE_SPEC(FViewFlowRevealPanelSpec)

void FViewFlowRevealPanelSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		Panel = CreateWidget<UViewFlowTestPanel>(World);
		TestNotNull(TEXT("panel"), Panel);
	});

	AfterEach([this]()
	{
		Panel = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("SetFlowReveal", [this]()
	{
		It("collapses the panel at progress 0", [this]()
		{
			Reveal(0.f, false);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::Collapsed);
			TestFalse(TEXT("interactive"), Panel->IsFlowInteractive());
		});

		It("shows a fading panel without hit testing", [this]()
		{
			Reveal(0.5f, false);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("reveal"), Panel->GetFlowReveal(), 0.5f);
		});

		It("makes an interactive panel hit testable", [this]()
		{
			Reveal(1.f, true);
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
			TestTrue(TEXT("interactive"), Panel->IsFlowInteractive());
		});

		It("leaves the render opacity to the subclass when there is no Reveal animation", [this]()
		{
			Reveal(0.25f, false);
			TestEqual(TEXT("at 0.25"), Panel->GetRenderOpacity(), 1.f);
			Reveal(0.f, false);
			TestEqual(TEXT("at 0"), Panel->GetRenderOpacity(), 1.f);
		});

		It("is interactive only from the interactive threshold", [this]()
		{
			Reveal(0.99f, true);
			TestFalse(TEXT("below"), Panel->IsFlowInteractive());
			TestTrue(TEXT("below visibility"), Panel->GetVisibility() == ESlateVisibility::HitTestInvisible);
			Reveal(0.999f, true);
			TestTrue(TEXT("at"), Panel->IsFlowInteractive());
			TestTrue(TEXT("at visibility"), Panel->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
		});

		It("is never interactive when the flow says it is not", [this]()
		{
			Reveal(1.f, false);
			TestFalse(TEXT("interactive"), Panel->IsFlowInteractive());
			TestTrue(TEXT("visibility"), Panel->GetVisibility() == ESlateVisibility::HitTestInvisible);
		});

		It("uses the threshold set on the panel", [this]()
		{
			Panel->InteractiveThreshold = 0.5f;
			Reveal(0.6f, true);
			TestTrue(TEXT("interactive"), Panel->IsFlowInteractive());
		});
	});

	Describe("Tilt", [this]()
	{
		It("refreshes a tilt box inside a nested user widget on tick", [this]()
		{
			UViewFlowTestPanelOther* Inner = CreateWidget<UViewFlowTestPanelOther>(World);
			UViewFlowTiltBox* NestedBox = Inner->WidgetTree->ConstructWidget<UViewFlowTiltBox>();
			Inner->WidgetTree->RootWidget = NestedBox;
			UOverlay* PanelRoot = Panel->WidgetTree->ConstructWidget<UOverlay>();
			PanelRoot->AddChild(Inner);
			Panel->WidgetTree->RootWidget = PanelRoot;

			NestedBox->SetParallax(FVector2D(1.0, 1.0));
			NestedBox->ApplyParallaxTranslation();
			TestFalse(TEXT("the box starts moved by the parallax"), NestedBox->GetRenderTransform().Translation.IsNearlyZero());

			Panel->TickForTest();
			TestTrue(TEXT("the tick gave the nested box the director's parallax, 0 without a director"), NestedBox->GetRenderTransform().Translation.IsNearlyZero());
		});
	});

	Describe("RestoreFocus", [this]()
	{
		BeforeEach([this]()
		{
			DefaultWidget = NewObject<UImage>(Panel);
			LastWidget = NewObject<UImage>(Panel);
			Panel->TestDefaultFocus = DefaultWidget;
			Reveal(1.f, true);
			Panel->FocusedWidgets.Reset();
		});

		It("focuses the default widget when no widget had focus before", [this]()
		{
			Panel->RestoreFocus();
			TestEqual(TEXT("focus calls"), Panel->FocusedWidgets.Num(), 1);
			TestTrue(TEXT("default widget"), Panel->FocusedWidgets.Num() == 1 && Panel->FocusedWidgets[0] == DefaultWidget);
		});

		It("focuses the widget that had focus last before the default one", [this]()
		{
			Panel->SetLastFocusedForTest(LastWidget);
			Panel->RestoreFocus();
			TestEqual(TEXT("focus calls"), Panel->FocusedWidgets.Num(), 1);
			TestTrue(TEXT("last widget"), Panel->FocusedWidgets.Num() == 1 && Panel->FocusedWidgets[0] == LastWidget);
		});

		It("does nothing while a widget of the panel has focus", [this]()
		{
			Panel->bTestHasFocus = true;
			Panel->RestoreFocus();
			TestEqual(TEXT("focus calls"), Panel->FocusedWidgets.Num(), 0);
		});

		It("does nothing when the panel is not interactive", [this]()
		{
			Reveal(1.f, false);
			Panel->RestoreFocus();
			TestEqual(TEXT("focus calls"), Panel->FocusedWidgets.Num(), 0);
		});

		It("does nothing while the game is paused", [this]()
		{
			APlayerState* Pauser = World->SpawnActor<APlayerState>();
			World->GetWorldSettings()->SetPauserPlayerState(Pauser);
			TestTrue(TEXT("paused"), World->IsPaused());
			Panel->RestoreFocus();
			TestEqual(TEXT("focus calls"), Panel->FocusedWidgets.Num(), 0);
		});
	});

	Describe("GetFlowDefaultFocus", [this]()
	{
		It("is the panel's DefaultFocus widget, and none without one", [this]()
		{
			UViewFlowTestPlainPanel* PlainPanel = CreateWidget<UViewFlowTestPlainPanel>(World);
			TestNotNull(TEXT("panel"), PlainPanel);
			TestNull(TEXT("no DefaultFocus widget"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(PlainPanel));
			UImage* FocusWidget = NewObject<UImage>(PlainPanel);
			PlainPanel->SetDefaultFocusForTest(FocusWidget);
			TestTrue(TEXT("DefaultFocus widget"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(PlainPanel) == FocusWidget);
		});
	});

	Describe("RestoreFocus result", [this]()
	{
		It("is false when the focus cannot be taken", [this]()
		{
			UViewFlowTestPlainPanel* PlainPanel = CreateWidget<UViewFlowTestPlainPanel>(World);
			TestNotNull(TEXT("panel"), PlainPanel);
			PlainPanel->SetDefaultFocusForTest(NewObject<UImage>(PlainPanel));
			IViewFlowRevealable::Execute_SetFlowReveal(PlainPanel, 1.f, true);
			TestFalse(TEXT("no player to take the focus"), PlainPanel->RestoreFocus());
		});

		It("reports whether the focus was taken", [this]()
		{
			Reveal(1.f, true);
			Panel->TestDefaultFocus = NewObject<UImage>(Panel);
			TestTrue(TEXT("focus taken"), Panel->RestoreFocus());
			Panel->bTestFocusTaken = false;
			TestFalse(TEXT("focus not taken"), Panel->RestoreFocus());
		});
	});
}

#endif
