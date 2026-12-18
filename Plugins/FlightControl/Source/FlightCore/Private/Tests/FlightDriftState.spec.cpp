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
		TestEqual(*(Name + TEXT("ChargeSeconds")), S.ChargeSeconds, 0.f);
		TestEqual(*(Name + TEXT("BoostRemaining")), S.BoostRemaining, 0.f);
		TestEqual(*(Name + TEXT("BoostPower")), S.BoostPower, 0.f);
		TestEqual(*(Name + TEXT("GripLossRemaining")), S.GripLossRemaining, 0.f);
		TestFalse(*(Name + TEXT("bHandbrakeHeld")), S.bHandbrakeHeld);
		TestEqual(*(Name + TEXT("DriftTransitions")), S.DriftTransitions, 0);
		TestEqual(*(Name + TEXT("BoostCount")), S.BoostCount, 0);
		TestEqual(*(Name + TEXT("LastBoostLevel")), S.LastBoostLevel, 0);
		TestEqual(*(Name + TEXT("Direction")), S.Direction, 0);
		TestEqual(*(Name + TEXT("Slide")), S.Slide, 0.f);
		TestEqual(*(Name + TEXT("SlideRate")), S.SlideRate, 0.f);
		TestFalse(*(Name + TEXT("bSlideBroken")), S.bSlideBroken);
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
		S.ChargeSeconds = 2.1f;
		S.BoostRemaining = 0.3f;
		S.BoostPower = 0.5f;
		S.GripLossRemaining = 0.2f;
		S.bHandbrakeHeld = true;
		S.DriftTransitions = 3;
		S.BoostCount = 2;
		S.LastBoostLevel = 3;
		S.Direction = -1;
		S.Slide = -0.4f;
		S.SlideRate = 2.f;
		S.bSlideBroken = true;
		S.Reset();
		ExpectZeroed(TEXT("after Reset"), S);
	});

	It("FlightDriftCharge::Level floors the seconds per level and clamps to 0..3", [this]()
	{
		TestEqual(TEXT("0.99 s"), FlightDriftCharge::Level(0.99f, 1.f), 0);
		TestEqual(TEXT("1 s"), FlightDriftCharge::Level(1.f, 1.f), 1);
		TestEqual(TEXT("2 s"), FlightDriftCharge::Level(2.f, 1.f), 2);
		TestEqual(TEXT("3 s"), FlightDriftCharge::Level(3.f, 1.f), 3);
		TestEqual(TEXT("10 s"), FlightDriftCharge::Level(10.f, 1.f), 3);
		TestEqual(TEXT("negative"), FlightDriftCharge::Level(-1.f, 1.f), 0);
		TestEqual(TEXT("0.5 s per level"), FlightDriftCharge::Level(1.5f, 0.5f), 3);
		TestEqual(TEXT("seconds per level floored at 0.05"), FlightDriftCharge::Level(0.1f, 0.f), 2);
	});

	It("FlightDriftCharge::Fraction is the seconds over three levels, 0-1", [this]()
	{
		TestEqual(TEXT("1.5 s"), FlightDriftCharge::Fraction(1.5f, 1.f), 0.5f);
		TestEqual(TEXT("0 s"), FlightDriftCharge::Fraction(0.f, 1.f), 0.f);
		TestEqual(TEXT("capped"), FlightDriftCharge::Fraction(10.f, 1.f), 1.f);
		TestEqual(TEXT("0.5 s per level"), FlightDriftCharge::Fraction(0.75f, 0.5f), 0.5f);
	});
}

#endif
