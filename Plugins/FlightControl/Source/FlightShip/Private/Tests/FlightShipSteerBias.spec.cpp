#include "Misc/AutomationTest.h"

#include <limits>

#include "FlightControlMath.h"
#include "FlightShipTestLogCapture.h"
#include "FlightShipTestWorld.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipSteerBiasSpec, "FlightControl.Ship.SteerBias",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;

	void TickShip(float Dt)
	{
		FlightShipTest::TickShip(Ship, Dt);
	}

	/** The hand-off the physics thread will fly next, copied under the lock as physics copies it. */
	AFlightShipPawn::FPhysicsCommand StoredCommand()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->PhysicsCommand;
	}

	/** Holds Raw as the player's input and ticks one frame. */
	void Drive(const FFlightRawInput& Raw)
	{
		FlightShipTest::Input(Ship, Raw, 1.f / 60.f);
	}

	/** A raw input with the given stick and nothing else. */
	static FFlightRawInput Stick(float Turn, float Pitch)
	{
		FFlightRawInput Raw;
		Raw.Turn = Turn;
		Raw.Pitch = Pitch;
		return Raw;
	}

	/** The shaped Turn the pilot makes of Raw: the bias is added to this, not to the raw stick. */
	float ShapedTurn(const FFlightRawInput& Raw) const
	{
		FFlightControlParams Control;
		Ship->GetEffectiveControlParams(Control);
		return FlightControlMath::ShapeInput(Raw, Ship->GetBodyParams(), Control).Turn;
	}

END_DEFINE_SPEC(FFlightShipSteerBiasSpec)

void FFlightShipSteerBiasSpec::Define()
{
	BeforeEach([this]()
	{
		World = FlightShipTest::CreateWorld();
		Ship = FlightShipTest::SpawnShip(World);
		TestNotNull(TEXT("ship spawned"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("adds the bias to the shaped stick and clamps the sum", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// The stick at 0.8 shapes to about 0.669; + 0.6 passes the stick's full right, so the sum clamps to 1.
		Ship->SetSteerBias(TEXT("Assist"), 0.6f, 0.f);
		Drive(Stick(0.8f, 0.f));
		TestEqual(TEXT("shaped 0.8 plus 0.6 clamps to 1"), StoredCommand().Command.Turn, 1.f, 1e-6f);

		// A full left stick shapes to -1: + 0.6 keeps it inside the range, so no clamp.
		Drive(Stick(-1.f, 0.f));
		TestEqual(TEXT("shaped -1 plus 0.6 is -0.4"), StoredCommand().Command.Turn, -0.4f, 1e-5f);
	});

	It("adds the bias after the shaping, not to the raw stick", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// 0.5 shapes to about 0.264 with the default deadzone and exponent. Adding 0.2 to the shaped value gives about
		// 0.464; adding it to the raw stick first would shape 0.7 to about 0.52 instead, so the shaping's own value
		// pins the order.
		Ship->SetSteerBias(TEXT("Assist"), 0.2f, 0.f);
		const FFlightRawInput Raw = Stick(0.5f, 0.f);
		const float Shaped = ShapedTurn(Raw);
		Drive(Raw);
		TestEqual(TEXT("the shaped stick plus the bias"), StoredCommand().Command.Turn, Shaped + 0.2f, 1e-5f);
	});

	It("clamps a bias when it is set", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetSteerBias(TEXT("Assist"), 2.f, -2.f);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the bias is set"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the turn is clamped to 1"), Turn, 1.f);
		TestEqual(TEXT("the pitch is clamped to -1"), Pitch, -1.f);

		Drive(FFlightRawInput());
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("the clamped turn flies"), Command.Command.Turn, 1.f, 1e-6f);
		TestEqual(TEXT("the clamped pitch flies"), Command.Command.Pitch, -1.f, 1e-6f);
	});

	It("a pitch bias flies the pitch and turns the level-off off, and a turn bias keeps it", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetSteerBias(TEXT("Assist"), 0.f, 0.3f);
		Drive(FFlightRawInput());
		AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("the centred stick plus the pitch bias"), Command.Command.Pitch, 0.3f, 1e-5f);
		TestFalse(TEXT("the pitch bias turns the level-off off"), Command.Command.bAutoLevel);

		Ship->ClearSteerBias(TEXT("Assist"));
		Ship->SetSteerBias(TEXT("Assist"), 0.2f, 0.f);
		Drive(FFlightRawInput());
		Command = StoredCommand();
		TestEqual(TEXT("the centred stick plus the turn bias"), Command.Command.Turn, 0.2f, 1e-6f);
		TestTrue(TEXT("a turn bias leaves the level-off on"), Command.Command.bAutoLevel);
	});

	It("an input block silences the stick but never the bias", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetSteerBias(TEXT("Assist"), 0.4f, 0.f);
		Ship->BlockInput(TEXT("Block"), static_cast<int32>(EFlightInputMask::Turn));
		Drive(Stick(1.f, 0.f));
		TestEqual(TEXT("the blocked stick leaves the bias alone"), StoredCommand().Command.Turn, 0.4f, 1e-6f);

		Ship->UnblockInput(TEXT("Block"));
		Drive(Stick(1.f, 0.f));
		TestEqual(TEXT("the unblocked full stick plus the bias clamps to 1"), StoredCommand().Command.Turn, 1.f, 1e-6f);
	});

	It("the reason set last applies, setting a reason again makes it last, and a clear falls back", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetSteerBias(TEXT("A"), 0.1f, 0.f);
		Ship->SetSteerBias(TEXT("B"), 0.2f, 0.f);
		Drive(FFlightRawInput());
		TestEqual(TEXT("B, the reason set last, applies"), StoredCommand().Command.Turn, 0.2f, 1e-6f);

		Ship->SetSteerBias(TEXT("A"), 0.1f, 0.f);
		Drive(FFlightRawInput());
		TestEqual(TEXT("setting A again makes it the last one"), StoredCommand().Command.Turn, 0.1f, 1e-6f);

		Ship->SetSteerBias(TEXT("B"), 0.2f, 0.f);
		Ship->ClearSteerBias(TEXT("B"));
		Drive(FFlightRawInput());
		TestEqual(TEXT("clearing B falls back to A"), StoredCommand().Command.Turn, 0.1f, 1e-6f);

		Ship->ClearSteerBias(TEXT("A"));
		float Turn = 0.f;
		float Pitch = 0.f;
		TestFalse(TEXT("no bias left"), Ship->GetSteerBias(Turn, Pitch));
		Drive(FFlightRawInput());
		TestEqual(TEXT("no bias flies"), StoredCommand().Command.Turn, 0.f);
		TestTrue(TEXT("the level-off is back"), StoredCommand().Command.bAutoLevel);
	});

	It("keeps the biases across ResetTo and TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetSteerBias(TEXT("Assist"), 0.3f, 0.2f);

		Ship->ResetTo(FTransform::Identity);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("kept across ResetTo"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the turn after ResetTo"), Turn, 0.3f);
		TestEqual(TEXT("the pitch after ResetTo"), Pitch, 0.2f);
		Drive(FFlightRawInput());
		TestEqual(TEXT("the kept turn flies after ResetTo"), StoredCommand().Command.Turn, 0.3f, 1e-6f);
		TestEqual(TEXT("the kept pitch flies after ResetTo"), StoredCommand().Command.Pitch, 0.2f, 1e-6f);

		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.f, 0.f, 0.f)));
		TestTrue(TEXT("kept across TeleportTo"), Ship->GetSteerBias(Turn, Pitch));
		TestEqual(TEXT("the turn after TeleportTo"), Turn, 0.3f);
		TestEqual(TEXT("the pitch after TeleportTo"), Pitch, 0.2f);
	});

	It("ignores a non-finite turn or pitch with one Warning each", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const float NotANumber = std::numeric_limits<float>::quiet_NaN();
		const float Infinity = std::numeric_limits<float>::infinity();
		AddExpectedMessage(TEXT("SetSteerBias:"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2, /*IsRegex=*/false);
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->SetSteerBias(TEXT("Assist"), NotANumber, 0.f);
		Ship->SetSteerBias(TEXT("Assist"), 0.f, Infinity);

		// The automation framework downgrades a Warning it expects to Verbose before the log devices see it
		// (AutomationTest.cpp); AddExpectedMessage above pins the count, and the capture pins one ignored call each.
		TestEqual(TEXT("one ignored call per Warning"),
			Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("SetSteerBias:")).Num(), 2);
		TestEqual(TEXT("no unexpected warning"),
			Capture.LinesContaining(ELogVerbosity::Warning, TEXT("SetSteerBias:")).Num(), 0);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestFalse(TEXT("no bias was stored"), Ship->GetSteerBias(Turn, Pitch));
	});

	It("logs a clear of an unknown reason once, and nothing for an active one", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// As ClearFOVOverride: the log remembers reasons for the whole process, so this one is unique to the run.
		const FName Typo = FlightShipTest::UniqueReason(TEXT("SteerBiasTypo"));
		const FString TypoLine = FString::Printf(TEXT("ClearSteerBias: no steer bias for reason '%s'"), *Typo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->ClearSteerBias(Typo);
		Ship->ClearSteerBias(Typo);
		TestEqual(TEXT("two clears of the same unknown reason log one line"),
			Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->SetSteerBias(TEXT("Assist"), 0.1f, 0.f);
		Ship->ClearSteerBias(TEXT("Assist"));
		TestEqual(TEXT("clearing a set reason logs nothing"),
			Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearSteerBias:")).Num(), 1);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
