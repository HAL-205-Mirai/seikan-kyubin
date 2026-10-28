#include "FlightShipConfig.h"

#include "EnhancedInputDeveloperSettings.h"
#include "PhysicsEngine/PhysicsSettings.h"

TArray<FString> FlightShipConfig::FindConfigProblems(bool bTickPhysicsAsync, bool bEnableUserSettings)
{
	TArray<FString> Problems;
	if (!bTickPhysicsAsync)
	{
		Problems.Add(TEXT("Project Settings > Engine > Physics > Tick Physics Async is off: the ship will not fly. Set [/Script/Engine.PhysicsSettings] bTickPhysicsAsync=True (and AsyncFixedTimeStepSize=0.008333) in Config/DefaultEngine.ini."));
	}
	if (!bEnableUserSettings)
	{
		Problems.Add(TEXT("Enhanced Input user settings are off: rebound flight keys will not be kept. Set [/Script/EnhancedInput.EnhancedInputDeveloperSettings] bEnableUserSettings=True in Config/DefaultInput.ini."));
	}
	return Problems;
}

TArray<FString> FlightShipConfig::FindProjectConfigProblems()
{
	return FindConfigProblems(
		GetDefault<UPhysicsSettings>()->bTickPhysicsAsync,
		GetDefault<UEnhancedInputDeveloperSettings>()->bEnableUserSettings != 0);
}
