#include "Misc/AutomationTest.h"
#include "FlightPilot.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightPilotSpec, "FlightControl.Core.FlightPilot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FFlightBodyParams P;
	FFlightControlParams C;

END_DEFINE_SPEC(FFlightPilotSpec)

void FFlightPilotSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
		P = FFlightBodyParams();
	});

	It("follows the trigger every frame and keeps no throttle setting", [this]()
	{
		FFlightPilot Pilot;
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		TestEqual(TEXT("pulled"), Pilot.Update(Raw, 0.1f, P, C).Thrust, 1.f, 1e-6f);
		TestEqual(TEXT("bar"), Pilot.Thrust, 1.f, 1e-6f);
		TestEqual(TEXT("released"), Pilot.Update(FFlightRawInput(), 0.1f, P, C).Thrust, 0.f);
		TestEqual(TEXT("bar released"), Pilot.Thrust, 0.f);
	});

	It("lights the afterburner only while the trigger is pulled", [this]()
	{
		FFlightPilot Pilot;
		FFlightRawInput Raw;
		Raw.bAfterburner = true;
		Pilot.Update(Raw, 0.1f, P, C);
		TestFalse(TEXT("A before RT"), Pilot.bAfterburner);
		Raw.Throttle = 1.f;
		TestTrue(TEXT("A with RT"), Pilot.Update(Raw, 0.1f, P, C).bAfterburner && Pilot.bAfterburner);
		Raw.Throttle = 0.f;
		Pilot.Update(Raw, 0.1f, P, C);
		TestFalse(TEXT("RT released, A held"), Pilot.bAfterburner);
	});

	It("turns the view with its own free-look tuning and recentres when released", [this]()
	{
		FFlightPilot Pilot;
		C.FreeLookStickRate = 200.f;
		FFlightRawInput Raw;
		Raw.LookStick = FVector2D(1.0, 0.0);
		Pilot.Update(Raw, 0.1f, P, C);
		TestTrue(TEXT("looking"), Pilot.bFreeLook);
		TestEqual(TEXT("200 deg/s for 0.1 s"), Pilot.FreeLook.Offset.X, 20.0, 1e-3);
		Pilot.Update(FFlightRawInput(), 10.f, P, C);
		TestFalse(TEXT("released"), Pilot.bFreeLook);
		TestTrue(TEXT("recentred"), Pilot.FreeLook.Rotation == FQuat::Identity && Pilot.FreeLook.Offset.IsZero());
	});

	It("passes the shaped sticks and the auto-level button", [this]()
	{
		FFlightPilot Pilot;
		FFlightRawInput Raw;
		Raw.Pitch = 1.f; Raw.Turn = -1.f;
		const FFlightCommand Command = Pilot.Update(Raw, 0.1f, P, C);
		TestTrue(TEXT("sticks"), FMath::IsNearlyEqual(Command.Pitch, 1.f) && FMath::IsNearlyEqual(Command.Turn, -1.f));
		TestFalse(TEXT("pitch held: no level-off"), Command.bAutoLevel);
		Raw.Pitch = 0.f;
		TestTrue(TEXT("pitch centred: level-off"), Pilot.Update(Raw, 0.1f, P, C).bAutoLevel);
		Raw.Pitch = 1.f; Raw.bAutoLevel = true;
		TestTrue(TEXT("button"), Pilot.Update(Raw, 0.1f, P, C).bAutoLevel);
	});

	It("resets to thrust off and the view centred", [this]()
	{
		FFlightPilot Pilot;
		Pilot.Thrust = 0.7f; Pilot.bAfterburner = true; Pilot.bFreeLook = true; Pilot.FreeLook.Offset = FVector2D(30.0, 10.0);
		Pilot.FreeLook.Rotation = FRotator(10.0, 30.0, 0.0).Quaternion(); Pilot.FreeLook.RateDegS = FVector(5.0, 0.0, 0.0);
		Pilot.Reset();
		TestTrue(TEXT("reset"), Pilot.Thrust == 0.f && !Pilot.bAfterburner && !Pilot.bFreeLook
			&& Pilot.FreeLook.Rotation == FQuat::Identity && Pilot.FreeLook.Offset.IsZero() && Pilot.FreeLook.RateDegS.IsZero());
	});
}

#endif
