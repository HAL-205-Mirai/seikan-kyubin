#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "Misc/Optional.h"
#include "UObject/StrongObjectPtr.h"

class UTexture2D;
class UWorld;
struct FSKKBScoreDrain;

/** The words and icon of the carried order's ticket. */
struct SEIKANKYUBIN_API FSKKBHudOrderContent
{
	FText CargoName;
	TWeakObjectPtr<UTexture2D> Icon;
	FText Destination;
	FText Condition;
	/** The order's rule cannot deliver yet: the ticket hides the destination. */
	bool bDestinationSealed = false;
};

/** A delivery's points as the ticket shows them: base points ×scale, then the sum. */
struct SEIKANKYUBIN_API FSKKBHudOrderSettlement
{
	/** The Base of every Delivery event, added. */
	float Sum = 0.f;
	/** The last Delivery event's points before its scale. */
	float BasePoints = 0.f;
	/** The last Delivery event's Scale. */
	float Scale = 1.f;
	/** The last Delivery event's PenaltyScale; under 1 a cargo rule failed. */
	float PenaltyScale = 1.f;
};

/** What the ORDER ticket reads for one tick. */
struct SEIKANKYUBIN_API FSKKBHudOrderFrame
{
	/** The ship carries an order, or one it has delivered is still waiting for its score. */
	bool bHasOrder = false;
	/** True on the one tick the carried order counts as delivered; bHasOrder is false then. */
	bool bDelivered = false;
	/** The delivery's score events, set with bDelivered; unset when no event came in time. */
	TOptional<FSKKBHudOrderSettlement> Settlement;
	/** Set while an order is tracked, and on the tick bDelivered is true. */
	TOptional<FSKKBHudOrderContent> Content;
};

namespace SKKBHudOrder
{
	/** The Delivery events in Drain, added onto Seen; unset when neither holds one. */
	SEIKANKYUBIN_API TOptional<FSKKBHudOrderSettlement> AddDeliveries(const FSKKBScoreDrain& Drain, TOptional<FSKKBHudOrderSettlement> Seen = {});

	/** The order's cargo rule title for the HUD; a dash without a rule or without a title. */
	SEIKANKYUBIN_API FText ConditionText(const UDeliveryOrder& Order);
}

/**
 * Turns the carried order and the score drain into FSKKBHudOrderFrame. An order that is no longer carried counts as delivered
 * when its state is Completed and as lost otherwise; a cargo in flight from a shooting gate stays tracked while its order is on the board.
 */
class SEIKANKYUBIN_API FSKKBHudOrderTracker
{
public:
	/** Ticks a delivery waits for its score event before the ticket settles without a sum. */
	static constexpr int32 MaxWaitTicks = 2;

	/** Carried is the order the player's ship carries now, null for none. World may be null: the destination then shows its PlanetId. */
	FSKKBHudOrderFrame Update(const UWorld* World, const UDeliveryOrder* Carried, TConstArrayView<TObjectPtr<UDeliveryOrder>> BoardOrders, const FSKKBScoreDrain& Drain);

	bool IsTracking() const { return Tracked.IsValid(); }

private:
	FSKKBHudOrderContent ReadContent(const UWorld* World, const UDeliveryOrder& Order);
	void StopTracking();

	/** Weak: the order belongs to the world; the owner of the tracker keeps it alive while it is read. */
	TWeakObjectPtr<const UDeliveryOrder> Tracked;
	FSKKBHudOrderContent LastContent;
	TOptional<FSKKBHudOrderSettlement> Seen;
	bool bAwaitingSum = false;
	int32 WaitedTicks = 0;
	FDeliveryPlaceRef CachedPlace;
	FText CachedPlaceName;
	bool bHasCachedPlace = false;
};
