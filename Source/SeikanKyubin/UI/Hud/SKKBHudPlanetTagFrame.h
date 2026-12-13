#pragma once

#include "CoreMinimal.h"
#include "SKKBHudPlanetTagFrame.generated.h"

/** Values of the planet tag; lengths are in the layer's local units, the prototype's stage px. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudPlanetTagTuning
{
	GENERATED_BODY()

	/** The anchor to the card's top edge at its ideal spot: the leader's length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float LeaderGap = 16.f;

	/** The card and its shadow stay this far inside the layer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float ScreenMargin = 32.f;

	/** The card's hard shadow, right and down; it counts in the screen margin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float ShadowOffset = 4.f;

	/** The leader meets the card at least this far inside its left and right edges (the card's corner radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float LeaderEdgeInset = 8.f;

	/** A free spot must be this much nearer to the ideal spot before a card leaves the spot it holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float AvoidHysteresis = 16.f;

	/** For fade in and fade out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0", Units = "s"))
	float FadeSeconds = 0.25f;

	/** Per second rate at which a card follows its avoidance offset, as the waypoint markers; 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0"))
	float SmoothingSpeed = 12.f;

	/** The card's opacity multiplier while it covers the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0", ClampMax = "1"))
	float OverShipOpacity = 0.5f;

	/** Time for the full change between 1 and OverShipOpacity; 0 changes at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag", meta = (ClampMin = "0", Units = "s"))
	float OverShipFadeSeconds = 0.15f;
};

namespace SKKBHudPlanetTag
{
	enum class ESide : uint8
	{
		Right,
		Left,
	};

	struct FPlacement
	{
		/** The card centred under the anchor, clamped into the margins. */
		FVector2D IdealTopLeft = FVector2D::ZeroVector;
		/** From the ideal spot to the free spot the card takes. */
		FVector2D Offset = FVector2D::ZeroVector;
		/** The card with its shadow at IdealTopLeft + Offset. */
		FBox2D CardBounds = FBox2D(ForceInit);
	};

	struct FLeader
	{
		/** The dot on the anchor. */
		FVector2D Start = FVector2D::ZeroVector;
		/** Where the leader meets the card's top edge. */
		FVector2D End = FVector2D::ZeroVector;
	};

	/** A shown card: where it is, how far it is moved off its ideal spot, how opaque. */
	struct FCardState
	{
		FVector2D TopLeft = FVector2D::ZeroVector;
		FVector2D Offset = FVector2D::ZeroVector;
		float Opacity = 0.f;
		/** False until the first spot and again after a fade out: the next offset is taken at once. */
		bool bHasPosition = false;
		/** The multiplier for a card over the ship: 1 clear, OverShipOpacity covering. */
		float ShipDim = 1.f;
	};

	/**
	 * The point of the sphere's outline seen from Eye, AngleDeg above the view's horizontal on Side. It lies on the tangent circle, so its
	 * projection is on the drawn rim; a circle round the centre's projection is not, as an off-axis sphere projects to a shifted ellipse.
	 * Eye must be outside the sphere.
	 */
	SEIKANKYUBIN_API FVector RimPoint(const FVector& Centre, double Radius, const FVector& Eye, const FRotator& ViewRotation, ESide Side, double AngleDeg);

	/**
	 * The card's spot under Anchor: centred on it, its top LeaderGap below it, clamped so that the card and its shadow are ScreenMargin inside
	 * the layer. When that ideal spot touches a blocker, the free spot nearest to it; candidates are exact edges (the ideal, flush with each
	 * blocker, the safe area's edges), not a grid. The spot at IdealTopLeft + CurrentOffset is kept while it is free and no candidate is
	 * nearer to the ideal by more than AvoidHysteresis. With no free spot the clamped ideal spot is returned. Rounded to whole units.
	 */
	SEIKANKYUBIN_API FPlacement Place(const FVector2D& Anchor, const FVector2D& CardSize, const FVector2D& LayerSize, const FSKKBHudPlanetTagTuning& Tuning,
		const FVector2D& CurrentOffset, TConstArrayView<FBox2D> Blockers);

	/**
	 * From the dot on Anchor to the card's top edge, ending at the anchor's X clamped between the card's edges less LeaderEdgeInset; rounded.
	 * Unset when the anchor is outside the layer or the card's top is not below it.
	 */
	SEIKANKYUBIN_API TOptional<FLeader> LeaderOf(const FVector2D& Anchor, const FVector2D& CardTopLeft, const FVector2D& CardSize, const FVector2D& LayerSize,
		const FSKKBHudPlanetTagTuning& Tuning);

	/**
	 * One tick of a card towards Target; unset fades it out where it is. A card with no position takes the offset at once and fades in;
	 * otherwise the offset follows at SmoothingSpeed and TopLeft is the target's ideal spot plus that offset. TopLeft is not rounded.
	 * ShipDim moves towards OverShipOpacity while bOverShip, else towards 1; a card with no position takes it at once. Without a Target
	 * ShipDim does not move, so a card fading out keeps its dim.
	 */
	SEIKANKYUBIN_API FCardState StepCard(const FCardState& State, const TOptional<FPlacement>& Target, bool bOverShip, float DeltaSeconds, const FSKKBHudPlanetTagTuning& Tuning);

	/** True when the card without its shadow strictly overlaps the ship box (touching edges do not); false without a ship box. */
	SEIKANKYUBIN_API bool CoversShip(const FVector2D& CardTopLeft, const FVector2D& CardSize, const TOptional<FBox2D>& ShipBox);
}
