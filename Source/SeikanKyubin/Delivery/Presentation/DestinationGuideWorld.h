#pragma once

#include "CoreMinimal.h"
#include "Delivery/Presentation/DestinationGuide.h"

class AActor;
class UCargoShotComponent;
class UDeliveryRouterComponent;
class UOrderBoardComponent;
class UWorld;

namespace DestinationGuide
{
	/** Every expressway in World; the one Ship rides now is marked bRidden. */
	SEIKANKYUBIN_API TArray<FExpresswayEnds> CollectExpressways(const UWorld& World, const AActor& Ship);

	/**
	 * The target the destination arrow shows from Ship: the board's current stops at their planets and shooting
	 * gates in World, chosen through World's expressways other than the one Ship rides. Unset when no stop has a location.
	 */
	SEIKANKYUBIN_API TOptional<FTarget> FindTarget(UWorld& World, const AActor& Ship,
		const UOrderBoardComponent& Board, const UCargoShotComponent* Shots, const UDeliveryRouterComponent* Router);
}
