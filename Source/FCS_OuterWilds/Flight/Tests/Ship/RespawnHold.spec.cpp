#include "Misc/AutomationTest.h"
#include "Flight/Ship/RespawnHold.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FRespawnHoldSpec, "FCS.Flight.Ship.RespawnHold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FRespawnHoldSpec)

void FRespawnHoldSpec::Define()
{
	It("fires once when the key has been held for a second", [this]()
	{
		FRespawnHold Hold;
		TestFalse(TEXT("half a second"), Hold.Update(true, 0.5f));
		TestEqual(TEXT("half way"), Hold.GetProgress(), 0.5f, 1e-6f);
		TestFalse(TEXT("three quarters"), Hold.Update(true, 0.25f));
		TestTrue(TEXT("a second"), Hold.Update(true, 0.25f));
		TestEqual(TEXT("no progress once fired"), Hold.GetProgress(), 0.f);
		TestFalse(TEXT("still held: not again"), Hold.Update(true, 5.f));
		TestEqual(TEXT("still no progress"), Hold.GetProgress(), 0.f);
	});

	It("starts over when the key is released early", [this]()
	{
		FRespawnHold Hold;
		TestFalse(TEXT("three quarters"), Hold.Update(true, 0.75f));
		TestFalse(TEXT("released"), Hold.Update(false, 0.1f));
		TestEqual(TEXT("progress cleared"), Hold.GetProgress(), 0.f);
		TestFalse(TEXT("half a second again"), Hold.Update(true, 0.5f));
		TestTrue(TEXT("a full second of the new hold"), Hold.Update(true, 0.5f));
	});

	It("fires again after the key is released and held again", [this]()
	{
		FRespawnHold Hold;
		TestTrue(TEXT("first"), Hold.Update(true, 1.f));
		TestFalse(TEXT("released"), Hold.Update(false, 0.1f));
		TestTrue(TEXT("second"), Hold.Update(true, 1.f));
	});

	It("fires in one long frame and never while the key is up", [this]()
	{
		FRespawnHold Hold;
		TestFalse(TEXT("up"), Hold.Update(false, 10.f));
		TestEqual(TEXT("no progress"), Hold.GetProgress(), 0.f);
		TestTrue(TEXT("one long frame"), Hold.Update(true, 2.f));
	});
}

#endif
