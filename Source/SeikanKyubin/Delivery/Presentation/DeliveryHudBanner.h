#pragma once

#include "CoreMinimal.h"
#include "UI/HudTypes.h"

class APawn;
struct FDeliveryFact;

namespace DeliveryHudBanner
{
	/** The banner PlayerShip's HUD shows for Fact: a pickup or a delivery of PlayerShip's own; unset for any other fact. */
	TOptional<FHudBannerRequest> ForFact(const FDeliveryFact& Fact, const APawn* PlayerShip);
}
