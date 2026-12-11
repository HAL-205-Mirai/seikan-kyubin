#pragma once

#include "CoreMinimal.h"
#include "CargoMap/CargoMapGeometry.h"
#include "CargoMap/CargoMapModel.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

DECLARE_DELEGATE_OneParam(FOnCargoMapSelectionPicked, const FCargoMapSelection&);

/** What the canvas draws besides the stars and planets. A hidden area cannot be picked. */
struct FCargoMapLayers
{
	bool bOrbits = true;
	bool bAreas = true;
	bool bLabels = true;
};

/** Draws an FCargoMapModel top-down; the wheel zooms about the cursor, the right button drags the view and a left click picks. */
class SCargoMapCanvas : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCargoMapCanvas) {}
		/** The item to highlight. */
		SLATE_ATTRIBUTE(FCargoMapSelection, Selection)
		/** Fires after a left click, also with an empty selection when the click hit nothing. */
		SLATE_EVENT(FOnCargoMapSelectionPicked, OnSelectionPicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Replaces the model and keeps the current view. */
	void SetModel(FCargoMapModel NewModel);
	const FCargoMapModel& GetModel() const { return Model; }

	FCargoMapLayers Layers;

	/** Shows the whole model; takes effect at the next paint, when the canvas size is known. */
	void FitToModel();

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	FCargoMapModel Model;
	TAttribute<FCargoMapSelection> Selection;
	FOnCargoMapSelectionPicked OnSelectionPicked;
	FVector2D LeftPressPoint = FVector2D::ZeroVector;
	// Painting applies a pending fit, because only then the canvas size is known.
	mutable FCargoMapView View;
	mutable bool bFitPending = true;
};
