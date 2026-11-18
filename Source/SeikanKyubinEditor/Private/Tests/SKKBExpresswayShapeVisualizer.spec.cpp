#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "ComponentVisualizer.h"
#include "Editor/UnrealEdEngine.h"
#include "Expressway/SKKBExpresswayShapeHandles.h"
#include "GameFramework/Actor.h"
#include "SKKBExpresswayShapeVisualizer.h"
#include "UnrealEdGlobals.h"
#include "UnrealWidget.h"

BEGIN_DEFINE_SPEC(FSKKBExpresswayShapeVisualizerSpec, "SKKB.Editor.ExpresswayShapeVisualizer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBExpresswayShapeVisualizerSpec)

void FSKKBExpresswayShapeVisualizerSpec::Define()
{
	It("registers the shape-handle visualizer for the marker component", [this]()
	{
		if (!TestNotNull(TEXT("GUnrealEd"), GUnrealEd))
		{
			return;
		}

		// The module's StartupModule registers it; the interactive drag itself is checked in the editor by hand.
		const TSharedPtr<FComponentVisualizer> ShapeVisualizer =
			GUnrealEd->FindComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass());
		TestTrue(TEXT("USKKBExpresswayShapeHandles has a component visualizer"), ShapeVisualizer.IsValid());
	});

	It("keeps the actor selected on a handle click so the move gizmo stays", [this]()
	{
		if (!TestNotNull(TEXT("GUnrealEd"), GUnrealEd))
		{
			return;
		}

		const TSharedPtr<FComponentVisualizer> ShapeVisualizer =
			GUnrealEd->FindComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass());
		if (!TestTrue(TEXT("the shape visualizer is registered"), ShapeVisualizer.IsValid()))
		{
			return;
		}

		// The marker is a plain UActorComponent. Auto-selecting it on a click would replace the actor selection with
		// a component that has no scene component (FLegacyEdModeWidgetHelper::ShouldDrawWidget then hides the
		// transform widget), so the click keeps the actor selected and the gizmo on GetWidgetLocation's point.
		TestFalse(TEXT("a handle click does not select the marker component"), ShapeVisualizer->ShouldAutoSelectElementOnHandleClick());
	});

	It("classifies the hit proxy under a left-button press", [this]()
	{
		using EClickTarget = FSKKBExpresswayShapeVisualizer::ESKKBExpresswayShapeClickTarget;

		TestTrue(TEXT("no hit proxy is something else"),
			FSKKBExpresswayShapeVisualizer::ClassifyClickTarget(nullptr) == EClickTarget::Other);

		// One of our points: a null component is enough, the classification only looks at the proxy type.
		HSKKBExpresswayShapeHandleProxy HandleProxy(nullptr, SKKBExpresswayShapeHandles::EHandle::Funnel, false);
		TestTrue(TEXT("one of our points is a handle"),
			FSKKBExpresswayShapeVisualizer::ClassifyClickTarget(&HandleProxy) == EClickTarget::Handle);

		HWidgetAxis AxisProxy(EAxisList::X);
		TestTrue(TEXT("a gizmo axis is a widget axis"),
			FSKKBExpresswayShapeVisualizer::ClassifyClickTarget(&AxisProxy) == EClickTarget::WidgetAxis);
	});

	It("ends the handle selection on a click that is not a point or the gizmo", [this]()
	{
		using EClickTarget = FSKKBExpresswayShapeVisualizer::ESKKBExpresswayShapeClickTarget;

		// A gate diamond is handled by the editor mode tools (`FLegacyEdModeWidgetHelper::HandleClick` sets its
		// edited property and consumes the click), so the component visualizer never gets a click callback for it.
		// The press-time check must end our selection, or GetWidgetLocation/InputWidgetDelta keep serving our handle
		// and the gate's drag is stolen.
		TestTrue(TEXT("the backdrop, the actor or a gate diamond ends editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingFromClick(EClickTarget::Other));
		TestFalse(TEXT("a click on one of our points keeps editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingFromClick(EClickTarget::Handle));
		TestFalse(TEXT("a press on the gizmo starts the selected point's drag, so it keeps editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingFromClick(EClickTarget::WidgetAxis));
	});

	It("ends the shape selection when the edited expressway is no longer selected", [this]()
	{
		// One visualizer instance serves every expressway, and the editor keeps it active when the Outliner selects
		// another actor (the visualizer is the same object on both sides of EditorSelectUtils' check). The edited
		// owner itself must stay selected, or the gizmo would drag the old expressway's shape.
		const AActor* const Owner = GetDefault<AActor>();
		if (!TestNotNull(TEXT("an actor to stand in for the expressway"), Owner))
		{
			return;
		}

		// The selection hook is the editor engine's own; a test stands in for it to check the helper's rule.
		const TFunction<bool(const AActor*)> SavedHook = GIsActorSelectedInEditor;
		GIsActorSelectedInEditor = [](const AActor*) { return true; };
		TestFalse(TEXT("a selected expressway keeps editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingForSelection(Owner));
		GIsActorSelectedInEditor = [](const AActor*) { return false; };
		TestTrue(TEXT("an expressway that is no longer selected ends editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingForSelection(Owner));
		GIsActorSelectedInEditor = SavedHook;

		TestTrue(TEXT("a deleted owner ends editing"),
			FSKKBExpresswayShapeVisualizer::ShouldEndEditingForSelection(nullptr));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
