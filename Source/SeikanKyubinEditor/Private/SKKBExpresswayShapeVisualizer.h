#pragma once

#include "ComponentVisualizer.h"
#include "CoreMinimal.h"
#include "Expressway/ExpresswayShapeHandles.h"

class ASKKBExpressway;
class FCanvas;
class FPrimitiveDrawInterface;
class FSceneView;
class FViewport;
class USKKBExpresswayShapeHandles;
class AActor;

/** One drawn shape handle: which value it edits, and whether it is the mirrored handle at gate B. */
class HSKKBExpresswayShapeHandleProxy : public HComponentVisProxy
{
public:
	DECLARE_HIT_PROXY();

	HSKKBExpresswayShapeHandleProxy(const UActorComponent* InComponent,
		SKKBExpresswayShapeHandles::EHandle InHandle, bool bInMirrored)
		: HComponentVisProxy(InComponent, HPP_Wireframe)
		, Handle(InHandle)
		, bMirrored(bInMirrored)
	{}

	SKKBExpresswayShapeHandles::EHandle Handle;
	bool bMirrored = false;
};

/**
 * Draws and drags the five shape values of the expressway whose USKKBExpresswayShapeHandles marker is selected in the
 * level viewport. The marker component itself has no behaviour; this visualizer binds to it.
 *
 * The points only show with the Move tool active. Click a point to select it (the translate gizmo then sits on it),
 * and drag the gizmo: the drag is projected onto the handle's own direction, so only that value changes. The value
 * is shown beside the point. The funnel and the gate radius are symmetric, so each also has a point at gate B that
 * edits the same value.
 *
 * Each drag step writes the actor's shape field inside an FScopedTransaction ("Drag Expressway Shape", nested in
 * the viewport's own gizmo transaction, so the whole drag is one undo step) and then calls PostEditChangeProperty
 * with the field, which reruns the actor's construction and so redraws the tube, rings, funnels, markers and shells
 * while the handle moves.
 */
class FSKKBExpresswayShapeVisualizer : public FComponentVisualizer
{
public:
	/** What a left-button press landed on, as far as the handle selection cares. */
	enum class ESKKBExpresswayShapeClickTarget : uint8
	{
		/** Anything else: the backdrop, the actor, a gate's property diamond, another actor, ... */
		Other,

		/** One of the drawn shape handle points. */
		Handle,

		/** A transform gizmo axis (the press starts dragging the selected point). */
		WidgetAxis,
	};

	/** Classifies the hit proxy under a left-button press for ShouldEndEditingFromClick. */
	static ESKKBExpresswayShapeClickTarget ClassifyClickTarget(const HHitProxy* HitProxy);

	/** True when a left-button press on Target must end the handle selection. */
	static bool ShouldEndEditingFromClick(ESKKBExpresswayShapeClickTarget Target);

	/**
	 * True when the edited expressway can no longer be edited from the current selection: it has gone, or it is no
	 * longer selected in the editor. One visualizer instance serves every expressway, and the editor keeps it active
	 * across an Outliner selection change (the component visualizer is the same object on both sides of its check), so
	 * without this the gizmo would stay on the old expressway's handle and drag its shape while the Details panel
	 * shows the newly selected one.
	 */
	static bool ShouldEndEditingForSelection(const AActor* ExpresswayOwner);

	virtual bool HandleInputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key,
		EInputEvent Event) override;
	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View,
		FPrimitiveDrawInterface* PDI) override;
	virtual void DrawVisualizationHUD(const UActorComponent* Component, const FViewport* Viewport,
		const FSceneView* View, FCanvas* Canvas) override;
	virtual bool VisProxyHandleClick(FEditorViewportClient* InViewportClient, HComponentVisProxy* VisProxy,
		const FViewportClick& Click) override;
	virtual bool ShouldAutoSelectElementOnHandleClick() const override;
	virtual bool HandleInputDelta(FEditorViewportClient* ViewportClient, FViewport* Viewport,
		FVector& DeltaTranslate, FRotator& DeltaRotate, FVector& DeltaScale) override;
	virtual void TrackingStopped(FEditorViewportClient* InViewportClient, bool bInDidMove) override;
	virtual bool GetWidgetLocation(const FEditorViewportClient* ViewportClient, FVector& OutLocation) const override;
	virtual UActorComponent* GetEditedComponent() const override;
	virtual void EndEditing() override;

private:
	/** Writes GateA, GateB and FunnelLengthM for a funnel handle drag: one transaction, one Interactive event each. */
	bool DragFunnel(ASKKBExpressway* Expressway, const SKKBExpresswayMath::FShape& Shape,
		const FVector& NewHandleWorldCm);

	/** The marker component last clicked; weak, because the actor may be deleted or its components re-registered. */
	TWeakObjectPtr<USKKBExpresswayShapeHandles> EditedComponent;

	SKKBExpresswayShapeHandles::EHandle SelectedHandle = SKKBExpresswayShapeHandles::EHandle::GateRadius;

	/** Whether SelectedHandle is the mirrored handle at gate B (only the gate radius and the funnel have one). */
	bool bSelectedMirrored = false;

	bool bHasSelection = false;
};
