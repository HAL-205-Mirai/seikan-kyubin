#pragma once

#include "CoreMinimal.h"

/** The project settings the ship needs, checked when a ship begins play. Pure, so the messages can be tested. */
namespace FlightShipConfig
{
	/**
	 * One message per missing setting, empty when the project is set up. bEnhancedInputComponent: the default input
	 * component class is UEnhancedInputComponent or a subclass. AsyncFixedTimeStepSize: the async physics step, s,
	 * checked only while bTickPhysicsAsync is on.
	 */
	FLIGHTSHIP_API TArray<FString> FindConfigProblems(bool bTickPhysicsAsync, bool bEnableUserSettings, bool bEnhancedInputComponent, float AsyncFixedTimeStepSize);
	/** FindConfigProblems on this project's UPhysicsSettings, UInputSettings and UEnhancedInputDeveloperSettings. */
	FLIGHTSHIP_API TArray<FString> FindProjectConfigProblems();
}
