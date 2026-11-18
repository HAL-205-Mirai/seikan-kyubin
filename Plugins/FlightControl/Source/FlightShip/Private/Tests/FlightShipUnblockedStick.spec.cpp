#include "Misc/AutomationTest.h"

#include "FlightControlMath.h"
#include "FlightControlTuning.h"
#include "FlightShipTestWorld.h"
#include "Misc/ScopeLock.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipUnblockedStickSpec, "FlightControl.Ship.UnblockedStick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;

	/** The hand-off the physics thread will fly next, copied under the lock as physics copies it. */
	AFlightShipPawn::FPhysicsCommand StoredCommand()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->PhysicsCommand;
	}

	/** A raw input with the given stick and nothing else. */
	static FFlightRawInput Stick(float Turn, float Pitch)
	{
		FFlightRawInput Raw;
		Raw.Turn = Turn;
		Raw.Pitch = Pitch;
		return Raw;
	}

	/** The command the flight shapes Raw into, from the ship's own body and effective control numbers. */
	FFlightCommand Shaped(const FFlightRawInput& Raw) const
	{
		FFlightControlParams EffectiveControl;
		Ship->GetEffectiveControlParams(EffectiveControl);
		return FlightControlMath::ShapeInput(Raw, Ship->GetBodyParams(), EffectiveControl);
	}

END_DEFINE_SPEC(FFlightShipUnblockedStickSpec)

void FFlightShipUnblockedStickSpec::Define()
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

	It("is false before the first tick", [this]()
	{
		if (!Ship)
		{
			return;
		}
		float Turn = 1.f;
		float Pitch = 1.f;
		TestFalse(TEXT("no stick before the first tick"), Ship->GetUnblockedStick(Turn, Pitch));
	});

	It("reports the shaped stick, not the raw one", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FFlightRawInput Raw = Stick(0.5f, 0.f);
		const FFlightCommand Expected = Shaped(Raw);
		// The shaping moved the stick (the default dead zone and curve): the value cannot be the raw 0.5 by accident.
		TestFalse(TEXT("the shaping moves 0.5 off the raw value"), FMath::IsNearlyEqual(Expected.Turn, Raw.Turn, 1.0e-3f));

		FlightShipTest::Input(Ship, Raw, 1.f / 60.f);
		float Turn = 0.f;
		float Pitch = 1.f;
		TestTrue(TEXT("the stick is reported after a tick"), Ship->GetUnblockedStick(Turn, Pitch));
		TestEqual(TEXT("the shaped turn"), Turn, Expected.Turn, 1.0e-6f);
		TestEqual(TEXT("the shaped pitch"), Pitch, Expected.Pitch, 1.0e-6f);
	});

	It("keeps the shaped stick while the input block silences the command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FFlightRawInput Raw = Stick(0.5f, 0.f);
		const FFlightCommand Expected = Shaped(Raw);
		Ship->BlockInput(TEXT("Block"), static_cast<int32>(EFlightInputMask::Turn));

		FlightShipTest::Input(Ship, Raw, 1.f / 60.f);
		float Turn = 0.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the blocked stick is still reported"), Ship->GetUnblockedStick(Turn, Pitch));
		TestEqual(TEXT("the block leaves the unblocked stick alone"), Turn, Expected.Turn, 1.0e-6f);
		TestEqual(TEXT("the block silences the command's turn"), StoredCommand().Command.Turn, 0.f, 1.0e-6f);
	});

	It("follows the pitch inversion of the shaping", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightControlTuning* InvertedTuning = NewObject<UFlightControlTuning>();
		InvertedTuning->Control.bInvertPitch = true;
		FObjectProperty* TuningProperty =
			FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("the ship's Tuning property"), TuningProperty))
		{
			return;
		}
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, InvertedTuning);

		const FFlightRawInput Raw = Stick(0.f, 0.7f);
		const FFlightCommand Expected = Shaped(Raw);
		TestTrue(TEXT("the inverted shaping pushes the pitch down"), Expected.Pitch < 0.f);

		FlightShipTest::Input(Ship, Raw, 1.f / 60.f);
		float Turn = 1.f;
		float Pitch = 0.f;
		TestTrue(TEXT("the stick is reported with the tuning"), Ship->GetUnblockedStick(Turn, Pitch));
		TestEqual(TEXT("the pitch follows the inverted shaping"), Pitch, Expected.Pitch, 1.0e-6f);
		TestEqual(TEXT("the command flies the same inverted pitch"), StoredCommand().Command.Pitch, Expected.Pitch, 1.0e-6f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
