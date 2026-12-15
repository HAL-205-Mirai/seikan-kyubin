#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudWaypointFrame.h"
#include "SKKBHudWaypointLayerWidget.generated.h"

class UCanvasPanel;
class USKKBHudWaypointRanges;
class USKKBHudWaypointWidget;
class UWidget;

namespace SKKBHudWaypoint
{
	/** The bounding boxes of the visible widgets in the local space of LayerGeometry. */
	SEIKANKYUBIN_API TArray<FBox2D> VisibleRectsInLayer(TConstArrayView<TWeakObjectPtr<UWidget>> Widgets, const FGeometry& LayerGeometry);
}

/** A full-screen layer of waypoint markers above the planets of the current stops. It reads the world and ticks itself. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudWaypointLayerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The HUD panels the markers keep off while they are visible. */
	void SetAvoidedWidgets(TConstArrayView<UWidget*> Widgets);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** The distance bands; the layer hides every marker without it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	TObjectPtr<USKKBHudWaypointRanges> Ranges;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	FSKKBHudWaypointTuning Tuning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	TSubclassOf<USKKBHudWaypointWidget> MarkerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	FLinearColor LineColor = FLinearColor(FColor(0xFF, 0xC6, 0x1A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	FLinearColor LineShadowColor = FLinearColor(FColor(0x16, 0x30, 0x6B));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	float LineThickness = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	FVector2D LineShadowOffset = FVector2D(1.0, 2.0);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MarkerCanvas;

private:
	struct FPaintedLine
	{
		FSKKBHudWaypointLine Line;
		float Opacity = 1.f;
	};

	/**
	 * One target per current stop place, on screen or off: its planet, a shooting gate when that is nearer, or the
	 * expressway entry the trip there starts with. None without a ship, a game state or a camera.
	 */
	TArray<FSKKBHudWaypointTarget> CollectTargets(const FVector2D& LayerSize) const;

	USKKBHudWaypointWidget* MarkerWidgetAt(int32 Index);

	TArray<TWeakObjectPtr<UWidget>> AvoidedWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USKKBHudWaypointWidget>> MarkerPool;

	FSKKBHudWaypointMotion Motion;
	FSKKBHudWaypointFades Fades;
	TArray<FPaintedLine> PaintedLines;

	/** The layer spec builds markers through MarkerWidgetAt and reads the pool. */
	friend class FSKKBHudWaypointLayerSpec;
};
