#pragma once

#include "CoreMinimal.h"
#include "UI/HudTypes.h"

class UDeliveryOrder;

/** The carried order's special objective as the HUD shows it, in the game's words. */
namespace DeliveryHudObjective
{
	/** The two lines of Order's objective; hidden for an order without one. */
	FHudObjectiveText ForOrder(const UDeliveryOrder& Order);
}
