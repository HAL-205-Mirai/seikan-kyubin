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
		const TArray<FString> Problems = FlightShipConfig::FindConfigProblems(false, false, true, 1.f / 120.f);
		// Only read the entries when there are exactly two: a regression fails here, it does not crash the run.
		if (TestEqual(TEXT("two problems"), Problems.Num(), 2))
		{
			TestTrue(TEXT("async physics named"), Problems[0].Contains(TEXT("bTickPhysicsAsync=True")));
			TestTrue(TEXT("user settings named"), Problems[1].Contains(TEXT("bEnableUserSettings=True")));
		}
	});

	It("asks for the Enhanced Input component when the default input component is a plain one", [this]()
	{
		const TArray<FString> Problems = FlightShipConfig::FindConfigProblems(true, true, false, 1.f / 120.f);
		if (TestEqual(TEXT("one problem"), Problems.Num(), 1))
		{
			TestTrue(TEXT("the setting named"), Problems[0].Contains(TEXT("Default Input Component Class")));
			TestTrue(TEXT("the replacement named"), Problems[0].Contains(TEXT("EnhancedInputComponent")));
		}
	});

	It("does not ask for the step when async physics is off", [this]()
	{
		const TArray<FString> Problems = FlightShipConfig::FindConfigProblems(false, true, true, 1.f / 60.f);
		if (TestEqual(TEXT("one problem"), Problems.Num(), 1))
		{
			TestTrue(TEXT("the async setting named"), Problems[0].Contains(TEXT("bTickPhysicsAsync=True")));
			TestFalse(TEXT("the step is not a separate problem"), Problems[0].Contains(TEXT("The async physics step is not 1/120 s")));
		}
	});

	It("asks for the 1/120 s async physics step", [this]()
	{
		const TArray<FString> Problems = FlightShipConfig::FindConfigProblems(true, true, true, 1.f / 60.f);
		if (TestEqual(TEXT("one problem"), Problems.Num(), 1))
		{
			TestTrue(TEXT("the step named"), Problems[0].Contains(TEXT("AsyncFixedTimeStepSize=0.008333")));
		}
	});

	It("accepts the 1/120 s step, as the ini writes it", [this]()
	{
		TestEqual(TEXT("1/120"), FlightShipConfig::FindConfigProblems(true, true, true, 1.f / 120.f).Num(), 0);
		// The ini stores the step rounded to 0.008333: the check needs a tolerance for that.
		TestEqual(TEXT("0.008333"), FlightShipConfig::FindConfigProblems(true, true, true, 0.008333f).Num(), 0);
	});

	It("finds nothing to fix in a set-up project", [this]()
	{
		TestEqual(TEXT("all on"), FlightShipConfig::FindConfigProblems(true, true, true, 1.f / 120.f).Num(), 0);
		TestEqual(TEXT("this project"), FlightShipConfig::FindProjectConfigProblems().Num(), 0);
	});
}

#endif
