#include "SKKBExpresswayShapeVisualizer.h"

#include "CanvasTypes.h"
#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "EditorViewportClient.h"
#include "Engine/Engine.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayShapeHandles.h"
#include "LevelEditorViewport.h"
#include "SceneView.h"
#include "ScopedTransaction.h"
#include "UnrealClient.h"
#include "UnrealEdGlobals.h"
#include "UnrealWidget.h"
#include "UnrealWidgetFwd.h"
#include "UObject/UnrealType.h"

IMPLEMENT_HIT_PROXY(HSKKBExpresswayShapeHandleProxy, HComponentVisProxy);

#define LOCTEXT_NAMESPACE "SKKBExpresswayShapeVisualizer"

namespace
{
	/** The point's diameter in pixels; the selected one is drawn larger. */
	constexpr float ShapeHandlePointSize = 12.f;
	constexpr float ShapeHandleSelectedPointSize = 16.f;

	/** The line from the centre to the point. */
	constexpr float ShapeHandleLineThickness = 1.5f;

	ASKKBExpressway* ExpresswayOf(const UActorComponent* Component)
	{
		return Component ? Cast<ASKKBExpressway>(Component->GetOwner()) : nullptr;
	}

	/** One colour per value, so a planner can tell the points apart while they overlap. */
	FLinearColor ShapeHandlesColour(const SKKBExpresswayShapeHandles::EHandle Handle)
	{
		switch (Handle)
		{
		case SKKBExpresswayShapeHandles::EHandle::GateRadius:
			return FLinearColor(1.0f, 0.9f, 0.1f);
		case SKKBExpresswayShapeHandles::EHandle::GateField:
			return FLinearColor(0.1f, 1.0f, 0.2f);
		case SKKBExpresswayShapeHandles::EHandle::Funnel:
			return FLinearColor(0.1f, 0.8f, 1.0f);
		case SKKBExpresswayShapeHandles::EHandle::TubeRadius:
			return FLinearColor(1.0f, 0.5f, 0.1f);
		case SKKBExpresswayShapeHandles::EHandle::TubeField:
			return FLinearColor(1.0f, 0.2f, 1.0f);
		}
		return FLinearColor::White;
	}

	/** The English label the value is shown with; editor-only UI, so it is not translated. */
	const TCHAR* ShapeHandlesLabel(const SKKBExpresswayShapeHandles::EHandle Handle)
	{
		switch (Handle)
		{
		case SKKBExpresswayShapeHandles::EHandle::GateRadius:
			return TEXT("Gate radius");
		case SKKBExpresswayShapeHandles::EHandle::GateField:
			return TEXT("Gate field");
		case SKKBExpresswayShapeHandles::EHandle::Funnel:
			return TEXT("Funnel");
		case SKKBExpresswayShapeHandles::EHandle::TubeRadius:
			return TEXT("Tube radius");
		case SKKBExpresswayShapeHandles::EHandle::TubeField:
			return TEXT("Tube field");
		}
		return TEXT("");
	}

	/** The handles are the Move tool's: they only show while its gizmo is what can drag them. */
	bool IsMoveToolActive()
	{
		return GCurrentLevelEditingViewportClient == nullptr
			|| GCurrentLevelEditingViewportClient->GetWidgetMode() == UE::Widget::WM_Translate;
	}
}

FSKKBExpresswayShapeVisualizer::ESKKBExpresswayShapeClickTarget
FSKKBExpresswayShapeVisualizer::ClassifyClickTarget(const HHitProxy* HitProxy)
{
	if (HitProxy == nullptr)
	{
		return ESKKBExpresswayShapeClickTarget::Other;
	}
	if (HitProxy->IsA(HSKKBExpresswayShapeHandleProxy::StaticGetType()))
	{
		return ESKKBExpresswayShapeClickTarget::Handle;
	}
	if (HitProxy->IsA(HWidgetAxis::StaticGetType()))
	{
		return ESKKBExpresswayShapeClickTarget::WidgetAxis;
	}
	return ESKKBExpresswayShapeClickTarget::Other;
}

bool FSKKBExpresswayShapeVisualizer::ShouldEndEditingFromClick(const ESKKBExpresswayShapeClickTarget Target)
{
	return Target == ESKKBExpresswayShapeClickTarget::Other;
}

bool FSKKBExpresswayShapeVisualizer::ShouldEndEditingForSelection(const AActor* ExpresswayOwner)
{
	// One visualizer serves every expressway, and the editor keeps it active when the Outliner selects another actor
	// (EditorSelectUtils compares GetEditedComponent() on the same instance, so the check always passes). The edited
	// owner itself must still be selected, or the gizmo would stay on its handle and drag its shape while the Details
	// panel shows the newly selected actor.
	return !IsValid(ExpresswayOwner) || !ExpresswayOwner->IsSelectedInEditor();
}

bool FSKKBExpresswayShapeVisualizer::HandleInputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport,
	FKey Key, EInputEvent Event)
{
	// A press that is not on one of our points and not on the gizmo sitting on a selected point means the user is
	// interacting with something else. End the selection now: a gate's property diamond is handled by the editor
	// mode tools, so the component visualizer gets no click callback for it, and a stale selection would keep
	// answering GetWidgetLocation/InputWidgetDelta and steal the gate's drag. Returning false lets the click through.
	if (bHasSelection && Viewport && Key == EKeys::LeftMouseButton && Event == IE_Pressed)
	{
		if (ShouldEndEditingFromClick(ClassifyClickTarget(
			Viewport->GetHitProxy(Viewport->GetMouseX(), Viewport->GetMouseY()))))
		{
			EndEditing();
		}
	}
	return false;
}

void FSKKBExpresswayShapeVisualizer::DrawVisualization(const UActorComponent* Component, const FSceneView* View,
	FPrimitiveDrawInterface* PDI)
{
	const ASKKBExpressway* Expressway = ExpresswayOf(Component);
	if (!Expressway || !PDI || !IsMoveToolActive())
	{
		return;
	}

	const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();

	auto DrawHandle = [this, Component, PDI, &Shape](
		const SKKBExpresswayShapeHandles::EHandle Handle, const bool bMirrored, const FVector& LocationCm)
	{
		const bool bSelected = bHasSelection && EditedComponent.Get() == Component
			&& SelectedHandle == Handle && bSelectedMirrored == bMirrored;
		const FLinearColor Colour = ShapeHandlesColour(Handle);
		PDI->SetHitProxy(new HSKKBExpresswayShapeHandleProxy(Component, Handle, bMirrored));
		PDI->DrawPoint(LocationCm, Colour, bSelected ? ShapeHandleSelectedPointSize : ShapeHandlePointSize,
			SDPG_Foreground);
		PDI->SetHitProxy(nullptr);
		PDI->DrawLine(SKKBExpresswayShapeHandles::HandleCentre(Shape, Handle, bMirrored), LocationCm, Colour,
			SDPG_Foreground, ShapeHandleLineThickness);
	};

	for (const SKKBExpresswayShapeHandles::EHandle Handle : { SKKBExpresswayShapeHandles::EHandle::GateRadius,
		SKKBExpresswayShapeHandles::EHandle::GateField, SKKBExpresswayShapeHandles::EHandle::Funnel,
		SKKBExpresswayShapeHandles::EHandle::TubeRadius, SKKBExpresswayShapeHandles::EHandle::TubeField })
	{
		DrawHandle(Handle, false, SKKBExpresswayShapeHandles::HandleLocation(Shape, Handle));
	}

	// The funnel and the gate radius are symmetric: the same value has a handle at each end.
	DrawHandle(SKKBExpresswayShapeHandles::EHandle::GateRadius, true,
		SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius));
	DrawHandle(SKKBExpresswayShapeHandles::EHandle::Funnel, true,
		SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel));
}

void FSKKBExpresswayShapeVisualizer::DrawVisualizationHUD(const UActorComponent* Component,
	const FViewport* Viewport, const FSceneView* View, FCanvas* Canvas)
{
	if (!bHasSelection || EditedComponent.Get() != Component || !View || !Canvas || !GEngine || !IsMoveToolActive())
	{
		return;
	}

	const ASKKBExpressway* Expressway = ExpresswayOf(Component);
	if (!Expressway || ShouldEndEditingForSelection(Expressway))
	{
		return;
	}

	const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
	const FVector LocationCm = bSelectedMirrored
		? SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SelectedHandle)
		: SKKBExpresswayShapeHandles::HandleLocation(Shape, SelectedHandle);
	const FVector4 ScreenPoint = View->WorldToScreen(LocationCm);
	if (ScreenPoint.W <= 0.0)
	{
		return;
	}
	FVector2D Pixel;
	if (!View->ScreenToPixel(ScreenPoint, Pixel))
	{
		return;
	}

	const FString ValueText = FString::Printf(TEXT("%s %.1f m"), ShapeHandlesLabel(SelectedHandle),
		SKKBExpresswayShapeHandles::ValueM(Shape, SelectedHandle));
	Canvas->DrawShadowedString(Pixel.X + 12.0, Pixel.Y - 12.0, FStringView(ValueText),
		GEngine->GetSmallFont(), FLinearColor::White);
}

bool FSKKBExpresswayShapeVisualizer::VisProxyHandleClick(FEditorViewportClient* InViewportClient,
	HComponentVisProxy* VisProxy, const FViewportClick& Click)
{
	if (!VisProxy || !VisProxy->Component.IsValid()
		|| !VisProxy->IsA(HSKKBExpresswayShapeHandleProxy::StaticGetType()))
	{
		return false;
	}

	const HSKKBExpresswayShapeHandleProxy* const HandleProxy =
		static_cast<const HSKKBExpresswayShapeHandleProxy*>(VisProxy);
	EditedComponent = const_cast<USKKBExpresswayShapeHandles*>(
		Cast<USKKBExpresswayShapeHandles>(VisProxy->Component.Get()));
	SelectedHandle = HandleProxy->Handle;
	bSelectedMirrored = HandleProxy->bMirrored;
	bHasSelection = EditedComponent.IsValid();
	return bHasSelection;
}

bool FSKKBExpresswayShapeVisualizer::ShouldAutoSelectElementOnHandleClick() const
{
	// The marker is a plain UActorComponent, so selecting it would leave the editor's selection with no scene
	// component, and FLegacyEdModeWidgetHelper::ShouldDrawWidget hides the transform widget then: the point grows,
	// but there is nothing left to drag. Keep the actor selected instead - the gizmo then draws at GetWidgetLocation,
	// on the clicked point.
	return false;
}

bool FSKKBExpresswayShapeVisualizer::HandleInputDelta(FEditorViewportClient* ViewportClient, FViewport* Viewport,
	FVector& DeltaTranslate, FRotator& DeltaRotate, FVector& DeltaScale)
{
	if (!bHasSelection || !ViewportClient || ViewportClient->GetWidgetMode() != UE::Widget::WM_Translate
		|| DeltaTranslate.IsNearlyZero())
	{
		return false;
	}

	ASKKBExpressway* Expressway = ExpresswayOf(EditedComponent.Get());
	if (!Expressway)
	{
		return false;
	}
	// The Outliner may have selected another actor since the handle was clicked: end the stale selection now, before
	// the drag writes this expressway's shape while the Details panel shows the other one.
	if (ShouldEndEditingForSelection(Expressway))
	{
		EndEditing();
		return false;
	}

	const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
	const FVector HandleWorldCm = bSelectedMirrored
		? SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SelectedHandle)
		: SKKBExpresswayShapeHandles::HandleLocation(Shape, SelectedHandle);
	const FVector NewHandleWorldCm = HandleWorldCm + DeltaTranslate;

	// The funnel (gap) handle moves both gates and the funnel length together; the radius handles write one field.
	if (SelectedHandle == SKKBExpresswayShapeHandles::EHandle::Funnel)
	{
		return DragFunnel(Expressway, Shape, NewHandleWorldCm);
	}

	const FName ShapeFieldName(SKKBExpresswayShapeHandles::FieldName(SelectedHandle));
	FFloatProperty* const ShapeProperty = FindFProperty<FFloatProperty>(ASKKBExpressway::StaticClass(), ShapeFieldName);
	if (!ShapeProperty)
	{
		return false;
	}

	const double NewValueM = bSelectedMirrored
		? SKKBExpresswayShapeHandles::ApplyMirroredDrag(Shape, SelectedHandle, NewHandleWorldCm)
		: SKKBExpresswayShapeHandles::ApplyDrag(Shape, SelectedHandle, NewHandleWorldCm);

	// The viewport's gizmo drag has its own transaction open, so this nests into it: one undo step for the whole
	// drag, and Modify records the pre-drag value before the first write.
	const FScopedTransaction Transaction(LOCTEXT("DragExpresswayShape", "Drag Expressway Shape"));
	Expressway->Modify();
	ShapeProperty->SetPropertyValue_InContainer(Expressway, static_cast<float>(NewValueM));

	// The actor's owner is the shape: PostEditChangeProperty reruns its construction, which redraws everything the
	// new value sizes, and lets the details panel and the undo system see the change.
	FPropertyChangedEvent PropertyChangedEvent(ShapeProperty, EPropertyChangeType::Interactive);
	Expressway->PostEditChangeProperty(PropertyChangedEvent);
	return true;
}

bool FSKKBExpresswayShapeVisualizer::DragFunnel(ASKKBExpressway* Expressway,
	const SKKBExpresswayMath::FShape& Shape, const FVector& NewHandleWorldCm)
{
	FProperty* const GateAProperty =
		FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), GET_MEMBER_NAME_CHECKED(ASKKBExpressway, GateA));
	FProperty* const GateBProperty =
		FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), GET_MEMBER_NAME_CHECKED(ASKKBExpressway, GateB));
	FFloatProperty* const FunnelProperty = FindFProperty<FFloatProperty>(ASKKBExpressway::StaticClass(),
		GET_MEMBER_NAME_CHECKED(ASKKBExpressway, FunnelLengthM));
	if (!GateAProperty || !GateBProperty || !FunnelProperty)
	{
		return false;
	}

	const SKKBExpresswayShapeHandles::FFunnelDragResult DragResult =
		SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, NewHandleWorldCm, bSelectedMirrored);

	// The result is world centimetres; the actor's gates live in its own frame.
	const FTransform ActorTransform = Expressway->GetActorTransform();
	const FVector GateALocalCm = ActorTransform.InverseTransformPosition(DragResult.GateACm);
	const FVector GateBLocalCm = ActorTransform.InverseTransformPosition(DragResult.GateBCm);

	const FScopedTransaction Transaction(LOCTEXT("DragExpresswayShape", "Drag Expressway Shape"));
	Expressway->Modify();
	Expressway->GateA = GateALocalCm;
	Expressway->GateB = GateBLocalCm;
	Expressway->FunnelLengthM = static_cast<float>(DragResult.FunnelLengthM);

	// One event per field: the construction rerun, the details panel and the undo system all see each change.
	FPropertyChangedEvent GateAEvent(GateAProperty, EPropertyChangeType::Interactive);
	Expressway->PostEditChangeProperty(GateAEvent);
	FPropertyChangedEvent GateBEvent(GateBProperty, EPropertyChangeType::Interactive);
	Expressway->PostEditChangeProperty(GateBEvent);
	FPropertyChangedEvent FunnelEvent(FunnelProperty, EPropertyChangeType::Interactive);
	Expressway->PostEditChangeProperty(FunnelEvent);
	return true;
}

void FSKKBExpresswayShapeVisualizer::TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove)
{
	// The deltas are Interactive; one ValueSet at the end is the commit listeners that ignore Interactive changes
	// (the details panel among them) wait for. The viewport's transaction is still open here, so the change stays in
	// the same undo step. The funnel drag writes three fields; the radius handles write one.
	if (!bInDidMove || !bHasSelection)
	{
		return;
	}

	ASKKBExpressway* Expressway = ExpresswayOf(EditedComponent.Get());
	if (!Expressway)
	{
		return;
	}
	if (ShouldEndEditingForSelection(Expressway))
	{
		EndEditing();
		return;
	}

	TArray<FProperty*> ChangedProperties;
	if (SelectedHandle == SKKBExpresswayShapeHandles::EHandle::Funnel)
	{
		ChangedProperties.Add(FindFProperty<FProperty>(ASKKBExpressway::StaticClass(),
			GET_MEMBER_NAME_CHECKED(ASKKBExpressway, GateA)));
		ChangedProperties.Add(FindFProperty<FProperty>(ASKKBExpressway::StaticClass(),
			GET_MEMBER_NAME_CHECKED(ASKKBExpressway, GateB)));
		ChangedProperties.Add(FindFProperty<FProperty>(ASKKBExpressway::StaticClass(),
			GET_MEMBER_NAME_CHECKED(ASKKBExpressway, FunnelLengthM)));
	}
	else
	{
		ChangedProperties.Add(FindFProperty<FProperty>(ASKKBExpressway::StaticClass(),
			FName(SKKBExpresswayShapeHandles::FieldName(SelectedHandle))));
	}

	for (FProperty* const ChangedProperty : ChangedProperties)
	{
		if (ChangedProperty)
		{
			FPropertyChangedEvent PropertyChangedEvent(ChangedProperty, EPropertyChangeType::ValueSet);
			Expressway->PostEditChangeProperty(PropertyChangedEvent);
		}
	}
}

bool FSKKBExpresswayShapeVisualizer::GetWidgetLocation(const FEditorViewportClient* ViewportClient,
	FVector& OutLocation) const
{
	if (!bHasSelection || !ViewportClient || ViewportClient->GetWidgetMode() != UE::Widget::WM_Translate)
	{
		// A rotate or scale gizmo must not be parked on a point that is only shown (and only drags) in Move mode.
		return false;
	}
	const ASKKBExpressway* Expressway = ExpresswayOf(EditedComponent.Get());
	if (!Expressway || ShouldEndEditingForSelection(Expressway))
	{
		// A new selection must put the gizmo on the newly selected actor's pivot, not on our stale point.
		return false;
	}

	const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
	OutLocation = bSelectedMirrored
		? SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SelectedHandle)
		: SKKBExpresswayShapeHandles::HandleLocation(Shape, SelectedHandle);
	return true;
}

UActorComponent* FSKKBExpresswayShapeVisualizer::GetEditedComponent() const
{
	return bHasSelection ? EditedComponent.Get() : nullptr;
}

void FSKKBExpresswayShapeVisualizer::EndEditing()
{
	bHasSelection = false;
	EditedComponent = nullptr;
}

#undef LOCTEXT_NAMESPACE
