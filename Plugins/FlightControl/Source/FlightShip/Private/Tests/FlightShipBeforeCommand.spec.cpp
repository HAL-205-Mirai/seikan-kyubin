#include "Misc/AutomationTest.h"

#include "FlightControlMath.h"
#include "FlightShipTestListener.h"
#include "FlightShipTestWorld.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipBeforeCommandSpec, "FlightControl.Ship.BeforeCommand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;
	UFlightShipTestListener* Listener = nullptr;
	FDelegateHandle Handle;
	FDelegateHandle SecondHandle;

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

END_DEFINE_SPEC(FFlightShipBeforeCommandSpec)

void FFlightShipBeforeCommandSpec::Define()
{
	BeforeEach([this]()
	{
		// Actors initialized for play: the ship's dynamic OnReset only reaches the listener after that.
		World = FlightShipTest::CreateWorld();
		FlightShipTest::InitializeActorsForPlay(World);
		Ship = FlightShipTest::SpawnShip(World);
		TestNotNull(TEXT("ship spawned"), Ship);
		Handle.Reset();
		SecondHandle.Reset();
		Listener = nullptr;
		if (Ship)
		{
			Listener = NewObject<UFlightShipTestListener>(Ship);
			Ship->OnReset.AddDynamic(Listener, &UFlightShipTestListener::OnReset);
		}
	});

	AfterEach([this]()
	{
		if (Ship && Handle.IsValid())
		{
			Ship->OnBeforeCommand.Remove(Handle);
		}
		if (Ship && SecondHandle.IsValid())
		{
			Ship->OnBeforeCommand.Remove(SecondHandle);
		}
		Handle.Reset();
		SecondHandle.Reset();
		Listener = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("fires once per Tick with the frame's delta time", [this]()
	{
		if (!Ship)
		{
			return;
		}
		int32 Calls = 0;
		float LastDt = 0.f;
		Handle = Ship->OnBeforeCommand.AddLambda([&Calls, &LastDt](float Dt)
		{
			++Calls;
			LastDt = Dt;
		});
		TestEqual(TEXT("nothing fires before a Tick"), Calls, 0);

		FlightShipTest::Input(Ship, Stick(0.f, 0.f), 1.f / 60.f);
		TestEqual(TEXT("one call for one Tick"), Calls, 1);
		TestEqual(TEXT("the delta time is the Tick's"), LastDt, 1.f / 60.f, 1.0e-6f);

		FlightShipTest::Input(Ship, Stick(0.f, 0.f), 1.f / 30.f);
		TestEqual(TEXT("one more call for the next Tick"), Calls, 2);
		TestEqual(TEXT("the next delta time"), LastDt, 1.f / 30.f, 1.0e-6f);
	});

	It("sees this frame's shaped stick, also on the first Tick", [this]()
	{
		if (!Ship)
		{
			return;
		}
		float SeenTurn = -9.f;
		float SeenPitch = -9.f;
		bool bSeen = false;
		Handle = Ship->OnBeforeCommand.AddLambda([this, &SeenTurn, &SeenPitch, &bSeen](float)
		{
			bSeen = Ship->GetUnblockedStick(SeenTurn, SeenPitch);
		});

		float Turn = 0.f;
		float Pitch = 0.f;
		TestFalse(TEXT("no stick before the first Tick"), Ship->GetUnblockedStick(Turn, Pitch));

		const FFlightRawInput First = Stick(0.5f, 0.f);
		const FFlightCommand FirstShaped = Shaped(First);
		TestFalse(TEXT("the shaping moves 0.5 off the raw value"),
			FMath::IsNearlyEqual(FirstShaped.Turn, First.Turn, 1.0e-3f));
		FlightShipTest::Input(Ship, First, 1.f / 60.f);
		TestTrue(TEXT("the first Tick already has a stick when the hook fires"), bSeen);
		TestEqual(TEXT("the first frame's turn"), SeenTurn, FirstShaped.Turn, 1.0e-6f);
		TestEqual(TEXT("the first frame's pitch"), SeenPitch, FirstShaped.Pitch, 1.0e-6f);

		// The next frame's stick is the one the hook sees: no frame of lag.
		const FFlightRawInput Second = Stick(-0.8f, 0.6f);
		const FFlightCommand SecondShaped = Shaped(Second);
		FlightShipTest::Input(Ship, Second, 1.f / 60.f);
		TestEqual(TEXT("the second frame's turn, not the first's"), SeenTurn, SecondShaped.Turn, 1.0e-6f);
		TestEqual(TEXT("the second frame's pitch, not the first's"), SeenPitch, SecondShaped.Pitch, 1.0e-6f);
	});

	It("sees the stick before the input blocks, and its block silences this frame's command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		float SeenTurn = -9.f;
		Handle = Ship->OnBeforeCommand.AddLambda([this, &SeenTurn](float)
		{
			float Pitch = 0.f;
			Ship->GetUnblockedStick(SeenTurn, Pitch);
			Ship->BlockInput(TEXT("Gameplay"), static_cast<int32>(EFlightInputMask::Turn));
		});

		const FFlightRawInput Raw = Stick(0.5f, 0.f);
		const FFlightCommand RawShaped = Shaped(Raw);
		FlightShipTest::Input(Ship, Raw, 1.f / 60.f);
		TestEqual(TEXT("the hook read the unblocked stick"), SeenTurn, RawShaped.Turn, 1.0e-6f);
		TestEqual(TEXT("the block set in the hook silences the same frame's command"),
			StoredCommand().Command.Turn, 0.f, 1.0e-6f);
	});

	It("flies a steer bias and a carry the hook sets in the same frame's command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Handle = Ship->OnBeforeCommand.AddLambda([this](float)
		{
			Ship->SetSteerBias(TEXT("Gameplay"), 0.4f, 0.f);
			Ship->SetCarryVelocity(TEXT("Gameplay"), FVector(10.0, 0.0, 0.0), 100.f);
		});

		FlightShipTest::Input(Ship, Stick(0.f, 0.f), 1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("the bias is in the same frame's command"), Command.Command.Turn, 0.4f, 1.0e-6f);
		if (!TestEqual(TEXT("the carry is in the same frame's command"), Command.Carries.Num(), 1))
		{
			return;
		}
		TestEqual(TEXT("the carry's reason"), Command.Carries[0].Reason, FName(TEXT("Gameplay")));
		TestEqual(TEXT("the carry's target"), Command.Carries[0].TargetMs, FVector(10.0, 0.0, 0.0), 1.0e-6f);
	});

	// The hook is a broadcast scope like the Tick's own event block and OnContact: a ResetTo or TeleportTo from a
	// handler queues its notifications until the hook returns, and the Tick ends there instead of writing this
	// frame's command over the relocation.
	It("queues a reset's notifications until the hook returns", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		int32 ResetsSeenByLaterHandler = -1;
		int32 DepthSeenByLaterHandler = -1;
		bool bResetCalled = false;
		Handle = Ship->OnBeforeCommand.AddLambda([this, &bResetCalled](float)
		{
			if (!bResetCalled)
			{
				bResetCalled = true;
				Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(500.0, 0.0, 0.0)));
			}
		});
		SecondHandle = Ship->OnBeforeCommand.AddLambda([this, &ResetsSeenByLaterHandler, &DepthSeenByLaterHandler](float)
		{
			ResetsSeenByLaterHandler = Listener->ResetCount;
			DepthSeenByLaterHandler = Ship->BroadcastDepth;
		});

		FlightShipTest::Input(Ship, Stick(0.5f, 0.f), 1.f / 60.f);
		TestTrue(TEXT("the handler reset the ship"), bResetCalled);
		TestEqual(TEXT("the reset moved the ship"), Ship->GetActorLocation().X, 500.0, 1.0e-3);
		TestEqual(TEXT("a later handler is still inside the broadcast scope"), DepthSeenByLaterHandler, 1);
		TestEqual(TEXT("so OnReset has not been sent to it yet"), ResetsSeenByLaterHandler, 0);
		TestEqual(TEXT("OnReset is sent once the hook is over"), Listener->ResetCount, 1);
		TestEqual(TEXT("the scope is closed after the Tick"), Ship->BroadcastDepth, 0);
	});

	It("leaves a reset's cleared command in place: the Tick writes nothing over it", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Handle = Ship->OnBeforeCommand.AddLambda([this](float)
		{
			Ship->SetCarryVelocity(TEXT("Before"), FVector(10.0, 0.0, 0.0), 100.f);
			Ship->ResetTo(FTransform::Identity);
		});

		// The stick is pushed this frame; the reset in the hook ends it, so no turn reaches the command.
		const FFlightCommand Pushed = Shaped(Stick(0.8f, 0.f));
		TestTrue(TEXT("the stick shapes to a real turn"), FMath::Abs(Pushed.Turn) > 0.05f);
		FlightShipTest::Input(Ship, Stick(0.8f, 0.f), 1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("no stick outlives the reset"), Command.Command.Turn, 0.f, 1.0e-6f);
		TestEqual(TEXT("no carry outlives the reset"), Command.Carries.Num(), 0);
	});

	It("ends the Tick after a TeleportTo from the hook, keeping the last command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// One ordinary frame first: its command is the one the physics keeps flying.
		FlightShipTest::Input(Ship, Stick(0.8f, 0.f), 1.f / 60.f);
		const float FirstTurn = StoredCommand().Command.Turn;
		TestTrue(TEXT("the first frame flies a turn"), FMath::Abs(FirstTurn) > 0.05f);

		bool bTeleported = false;
		Handle = Ship->OnBeforeCommand.AddLambda([this, &bTeleported](float)
		{
			bTeleported = true;
			Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(700.0, 0.0, 0.0)));
		});
		FlightShipTest::Input(Ship, Stick(-0.5f, 0.f), 1.f / 60.f);
		TestTrue(TEXT("the handler teleported the ship"), bTeleported);
		TestEqual(TEXT("the ship moved"), Ship->GetActorLocation().X, 700.0, 1.0e-3);
		TestEqual(TEXT("the second frame's stick was not written over the warp"),
			StoredCommand().Command.Turn, FirstTurn, 1.0e-6f);
		TestEqual(TEXT("the scope is closed"), Ship->BroadcastDepth, 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
