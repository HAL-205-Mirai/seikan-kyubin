#include "Misc/AutomationTest.h"
#include "Flight/Control/Jet/JetPilot.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FJetPilotSpec, "FCS.Flight.Control.Jet.JetPilot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FJetControlParams J;
	FShipFlightParams P;

END_DEFINE_SPEC(FJetPilotSpec)

void FJetPilotSpec::Define()
{
	BeforeEach([this]()
	{
		J = FJetControlParams();
		P = FShipFlightParams();
	});

	It("derives the throttle from forward speed on entering and centres the view", [this]()
	{
		FJetPilot Pilot;
		Pilot.FreeLookOffset = FVector2D(30.0, 10.0);
		Pilot.bAfterburner = true;
		// Control forward is world +Y here; 6000 cm/s along it, plus sideslip that must not count.
		Pilot.Enter(FVector(2000.0, 6000.0, -500.0), FQuat(FRotator(0.0, 90.0, 0.0)), J);
		TestEqual(TEXT("throttle"), Pilot.Throttle, 0.5f, 1e-4f);
		TestFalse(TEXT("afterburner off"), Pilot.bAfterburner);
		TestTrue(TEXT("view centred"), Pilot.FreeLookOffset.IsNearlyZero());
	});

	It("holds the throttle between frames and passes the shaped command", [this]()
	{
		FJetPilot Pilot;
		Pilot.Throttle = 0.4f;
		FJetRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.Pitch = -1.f;
		Raw.Roll = 1.f;
		Raw.Yaw = -1.f;
		Raw.bAfterburner = true;
		Raw.bAutoLevel = true;
		FJetCommand Cmd = Pilot.Update(Raw, 0.2f, P, J);
		TestEqual(TEXT("throttle up"), Cmd.Throttle, 0.5f, 1e-5f);
		TestEqual(TEXT("pitch"), Cmd.Pitch, -1.f, 1e-6f);
		TestEqual(TEXT("roll"), Cmd.Roll, 1.f, 1e-6f);
		TestEqual(TEXT("yaw"), Cmd.Yaw, -1.f, 1e-6f);
		TestTrue(TEXT("afterburner"), Cmd.bAfterburner && Pilot.bAfterburner);
		TestTrue(TEXT("auto-level"), Cmd.bAutoLevel);
		Cmd = Pilot.Update(FJetRawInput(), 5.f, P, J);
		TestEqual(TEXT("held"), Cmd.Throttle, 0.5f, 1e-5f);
		TestFalse(TEXT("afterburner released"), Cmd.bAfterburner);
	});

	It("reverses the pitch command when bInvertPitch is set", [this]()
	{
		FJetPilot Pilot;
		FJetRawInput Raw;
		Raw.Pitch = -1.f;
		J.bInvertPitch = true;
		TestEqual(TEXT("pitch reversed"), Pilot.Update(Raw, 0.1f, P, J).Pitch, 1.f, 1e-6f);
	});

	It("turns the view with the mouse only while the right button is held", [this]()
	{
		FJetPilot Pilot;
		FJetRawInput Raw;
		Raw.Look = FVector2D(10.0, 0.0);
		Pilot.Update(Raw, 0.016f, P, J);
		TestTrue(TEXT("mouse alone does nothing"), Pilot.FreeLookOffset.IsNearlyZero() && !Pilot.bFreeLook);
		Raw.bFreeLook = true;
		Pilot.Update(Raw, 0.016f, P, J);
		TestEqual(TEXT("yaw"), Pilot.FreeLookOffset.X, 10.0 * J.FreeLookSensitivity, 1e-4);
		TestTrue(TEXT("looking"), Pilot.bFreeLook);
	});

	It("engages free look from the right stick past its deadzone and recentres after", [this]()
	{
		FJetPilot Pilot;
		FJetRawInput Raw;
		Raw.LookStick = FVector2D(0.1, 0.0); // inside the 0.15 stick deadzone
		Pilot.Update(Raw, 0.5f, P, J);
		TestFalse(TEXT("deadzone"), Pilot.bFreeLook);
		Raw.LookStick = FVector2D(1.0, 0.0);
		Pilot.Update(Raw, 0.5f, P, J);
		TestTrue(TEXT("looking"), Pilot.bFreeLook);
		TestEqual(TEXT("yaw"), Pilot.FreeLookOffset.X, 70.0, 1e-3);
		Pilot.Update(FJetRawInput(), 10.f, P, J);
		TestTrue(TEXT("recentred"), Pilot.FreeLookOffset.IsNearlyZero());
	});

	It("clears the afterburner and the view on exit, keeping nothing else live", [this]()
	{
		FJetPilot Pilot;
		Pilot.bAfterburner = true;
		Pilot.bFreeLook = true;
		Pilot.FreeLookOffset = FVector2D(50.0, 5.0);
		Pilot.Exit();
		TestFalse(TEXT("afterburner"), Pilot.bAfterburner);
		TestFalse(TEXT("free look"), Pilot.bFreeLook);
		TestTrue(TEXT("view centred"), Pilot.FreeLookOffset.IsNearlyZero());
	});
}

#endif
