#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBHudPlanetTagFrame.h"
#include "SKKBHudPlanetTagWidget.generated.h"

class APlanet;
class UCanvasPanel;
class USKKBHudPlanetTagCardWidget;
class USKKBHudWaypointRanges;
class UWidget;

/**
 * A tag card below every planet within the waypoint's close range, joined to the lowest point of its outline by a leader line. A card
 * moves off the HUD panels and the cards of nearer planets to the nearest free spot; it is never hidden by them. A full-screen layer
 * that reads the world and ticks itself; the leaders are painted, the cards are widgets.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudPlanetTagWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The HUD panels the cards keep off while they are visible. */
	void SetAvoidedWidgets(TConstArrayView<UWidget*> Widgets);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag")
	FSKKBHudPlanetTagTuning Tuning;

	/** A planet is tagged within the close range; the layer shows no tag without it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag")
	TObjectPtr<USKKBHudWaypointRanges> Ranges;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag")
	TSubclassOf<USKKBHudPlanetTagCardWidget> CardClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Leader")
	FLinearColor LeaderColour = FLinearColor::FromSRGBColor(FColor(0xFF, 0xC6, 0x1A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Leader")
	FLinearColor LeaderShadowColour = FLinearColor::FromSRGBColor(FColor(0x16, 0x30, 0x6B));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Leader", meta = (ClampMin = "0"))
	float LeaderThickness = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Leader")
	FVector2D LeaderShadowOffset = FVector2D(1.0, 2.0);

	/** The dot on the anchor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Leader", meta = (ClampMin = "0"))
	float LeaderDotRadius = 3.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> TagCanvas;

private:
	/** A tagged planet in view. */
	struct FPlanetOnScreen
	{
		const APlanet* Planet = nullptr;
		FText Name;
		double DistanceCm = 0.0;
		/** The lowest point of its outline in layer units; the card hangs below it. */
		FVector2D Anchor = FVector2D::ZeroVector;
		/** The box of its outline in layer units; invalid when part of it is behind the camera. */
		FBox2D Outline = FBox2D(ForceInit);
	};

	/** A card and the planet it shows; a card that faded out with no planet is reused. */
	struct FCard
	{
		TWeakObjectPtr<const APlanet> Planet;
		TObjectPtr<USKKBHudPlanetTagCardWidget> Widget;
		SKKBHudPlanetTag::FCardState State;
		TOptional<SKKBHudPlanetTag::FLeader> Leader;
	};

	/** The planets in close range that are in view, nearest first; they need an attributes row and a cargo receiver. */
	TArray<FPlanetOnScreen> FindPlanets(const FVector2D& LayerSize) const;

	/** The box of the ship's model parts (hull, wings, dish) in layer units; unset without a ship or when a corner of it does not project. */
	TOptional<FBox2D> FindShipBox() const;

	int32 CardIndexFor(const APlanet& Planet);

	TArray<FCard> CardPool;
	TArray<TWeakObjectPtr<UWidget>> AvoidedWidgets;
};
