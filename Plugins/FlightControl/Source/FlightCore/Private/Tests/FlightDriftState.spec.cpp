#include "Misc/AutomationTest.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDriftStateSpec, "FlightControl.Core.FlightDriftState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** Every field zero or false, the counters included. */
	void ExpectZeroed(const TCHAR* What, const FFlightDriftState& S)
	{
		const FString Name = FString(What) + TEXT(": ");
		TestFalse(*(Name + TEXT("bDrifting")), S.bDrifting);
		TestEqual(*(Name + TEXT("Charge")), S.Charge, 0.f);
		TestEqual(*(Name + TEXT("BoostRemaining")), S.BoostRemaining, 0.f);
		TestEqual(*(Name + TEXT("BoostPower")), S.BoostPower, 0.f);
		TestEqual(*(Name + TEXT("GripLossRemaining")), S.GripLossRemaining, 0.f);
		TestFalse(*(Name + TEXT("bHandbrakeHeld")), S.bHandbrakeHeld);
		TestEqual(*(Name + TEXT("DriftTransitions")), S.DriftTransitions, 0);
		TestEqual(*(Name + TEXT("BoostCount")), S.BoostCount, 0);
		TestEqual(*(Name + TEXT("LastBoostCharge")), S.LastBoostCharge, 0.f);
	}

END_DEFINE_SPEC(FFlightDriftStateSpec)

void FFlightDriftStateSpec::Define()
{
	It("starts at all zero / false", [this]()
	{
		ExpectZeroed(TEXT("fresh"), FFlightDriftState());
	});

	It("Reset() zeroes every field, the counters included", [this]()
	{
		FFlightDriftState S;
		S.bDrifting = true;
		S.Charge = 0.7f;
		S.BoostRemaining = 0.3f;
		S.BoostPower = 0.5f;
		S.GripLossRemaining = 0.2f;
		S.bHandbrakeHeld = true;
		S.DriftTransitions = 3;
		S.BoostCount = 2;
		S.LastBoostCharge = 0.9f;
		S.Reset();
		ExpectZeroed(TEXT("after Reset"), S);
	});
}

#endif
