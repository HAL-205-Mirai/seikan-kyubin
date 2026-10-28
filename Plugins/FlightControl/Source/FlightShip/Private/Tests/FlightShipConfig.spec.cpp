#include "Misc/AutomationTest.h"
#include "FlightShipConfig.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipConfigSpec, "FlightControl.Ship.FlightShipConfig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FFlightShipConfigSpec)

void FFlightShipConfigSpec::Define()
{
	It("asks for async physics and user settings when they are off", [this]()
	{
		const TArray<FString> Problems = FlightShipConfig::FindConfigProblems(false, false);
		// Only read the entries when there are exactly two: a regression fails here, it does not crash the run.
		if (TestEqual(TEXT("two problems"), Problems.Num(), 2))
		{
			TestTrue(TEXT("async physics named"), Problems[0].Contains(TEXT("bTickPhysicsAsync=True")));
			TestTrue(TEXT("user settings named"), Problems[1].Contains(TEXT("bEnableUserSettings=True")));
		}
	});

	It("finds nothing to fix in a set-up project", [this]()
	{
		TestEqual(TEXT("both on"), FlightShipConfig::FindConfigProblems(true, true).Num(), 0);
		TestEqual(TEXT("this project"), FlightShipConfig::FindProjectConfigProblems().Num(), 0);
	});
}

#endif
