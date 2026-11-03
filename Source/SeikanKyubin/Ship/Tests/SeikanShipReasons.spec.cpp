#include "Misc/AutomationTest.h"

#include "Ship/SeikanShipReasons.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipReasonsSpec, "SeikanKyubin.Ship.Reasons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSeikanShipReasonsSpec)

void FSeikanShipReasonsSpec::Define()
{
	It("keeps the reason name gameplay passes to the ship", [this]()
	{
		// The name crosses into Blueprint and saved data as a string; changing the constant's value would split it
		// from the callers that already pass "Aim".
		TestEqual(TEXT("Aim"), SeikanShipReasons::Aim, FName(TEXT("Aim")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
