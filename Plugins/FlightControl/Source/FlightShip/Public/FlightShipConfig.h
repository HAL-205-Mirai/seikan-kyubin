#pragma once

#include "CoreMinimal.h"

/** The project settings the ship needs, checked when a ship begins play. Pure, so the messages can be tested. */
namespace FlightShipConfig
{
	/** One message per missing setting, empty when the project is set up. */
	FLIGHTSHIP_API TArray<FString> FindConfigProblems(bool bTickPhysicsAsync, bool bEnableUserSettings);
	/** FindConfigProblems on this project's UPhysicsSettings and UEnhancedInputDeveloperSettings. */
	FLIGHTSHIP_API TArray<FString> FindProjectConfigProblems();
}
