#include "FlightShipConfig.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputDeveloperSettings.h"
#include "GameFramework/InputSettings.h"
#include "PhysicsEngine/PhysicsSettings.h"

namespace
{
	/** The async step the flight laws and the smoke's timing are written for: 120 Hz. */
	constexpr float ExpectedAsyncFixedTimeStepSize = 1.f / 120.f;
	/** Config/DefaultEngine.ini stores the step rounded to 0.008333, off 1/120 by about 3e-7. */
	constexpr float AsyncFixedTimeStepSizeTolerance = 1e-4f;
}

TArray<FString> FlightShipConfig::FindConfigProblems(bool bTickPhysicsAsync, bool bEnableUserSettings, bool bEnhancedInputComponent, float AsyncFixedTimeStepSize)
{
	TArray<FString> Problems;
	if (!bTickPhysicsAsync)
	{
		Problems.Add(TEXT("Project Settings > Engine > Physics > Tick Physics Async is off: the ship will not fly. Set [/Script/Engine.PhysicsSettings] bTickPhysicsAsync=True (and AsyncFixedTimeStepSize=0.008333) in Config/DefaultEngine.ini."));
	}
	// With async physics off the step is not used at all, and the message above already asks for both settings.
	if (bTickPhysicsAsync && !FMath::IsNearlyEqual(AsyncFixedTimeStepSize, ExpectedAsyncFixedTimeStepSize, AsyncFixedTimeStepSizeTolerance))
	{
		Problems.Add(TEXT("The async physics step is not 1/120 s: the flight laws are tuned for it and the ship would fly unevenly. Set [/Script/Engine.PhysicsSettings] AsyncFixedTimeStepSize=0.008333 in Config/DefaultEngine.ini."));
	}
	if (!bEnableUserSettings)
	{
		Problems.Add(TEXT("Enhanced Input user settings are off: rebound flight keys will not be kept. Set [/Script/EnhancedInput.EnhancedInputDeveloperSettings] bEnableUserSettings=True in Config/DefaultInput.ini."));
	}
	if (!bEnhancedInputComponent)
	{
		Problems.Add(TEXT("Project Settings > Engine > Input > Default Classes > Default Input Component Class is not Enhanced Input: the ship ignores player input. Set [/Script/Engine.InputSettings] DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent in Config/DefaultInput.ini."));
	}
	return Problems;
}

TArray<FString> FlightShipConfig::FindProjectConfigProblems()
{
	const UPhysicsSettings* Physics = GetDefault<UPhysicsSettings>();
	return FindConfigProblems(
		Physics->bTickPhysicsAsync,
		GetDefault<UEnhancedInputDeveloperSettings>()->bEnableUserSettings != 0,
		UInputSettings::GetDefaultInputComponentClass()->IsChildOf(UEnhancedInputComponent::StaticClass()),
		Physics->AsyncFixedTimeStepSize);
}
