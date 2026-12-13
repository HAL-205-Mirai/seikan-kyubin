#include "Misc/AutomationTest.h"

#include <initializer_list>
#include <limits>

#include "FlightCarry.h"
#include "FlightShipTestLogCapture.h"
#include "FlightShipTestWorld.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipCarrySpec, "FlightControl.Ship.Carry",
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

	/** The command entry for Reason, or nullptr. */
	static const FFlightCarryCommand* FindCarry(const TArray<FFlightCarryCommand>& Carries, FName Reason)
	{
		return Carries.FindByPredicate([Reason](const FFlightCarryCommand& Entry) { return Entry.Reason == Reason; });
	}

	/** How many command entries carry Reason (the command must hold each reason once). */
	static int32 CountCarries(const TArray<FFlightCarryCommand>& Carries, FName Reason)
	{
		int32 Count = 0;
		for (const FFlightCarryCommand& Entry : Carries)
		{
			Count += Entry.Reason == Reason ? 1 : 0;
		}
		return Count;
	}

	/** The serial the pawn set Reason under; 0 when the reason is not set. */
	uint32 SerialOf(FName Reason) const
	{
		const FFlightCarryCommand* Order = FindCarry(Ship->Carries, Reason);
		return Order ? Order->Serial : 0;
	}

	/** A carried velocity state as the physics thread's publish writes it. */
	static FFlightCarryState MakeCarryState(FName Reason, uint32 Serial, const FVector& VelocityMs)
	{
		FFlightCarryState State;
		State.Reason = Reason;
		State.Serial = Serial;
		State.VelocityMs = VelocityMs;
		return State;
	}

	/** Writes a post-step snapshot, exactly as a physics step's publish does, under the command lock. */
	void InjectSnapshot(uint32 Generation, std::initializer_list<FFlightCarryState> States)
	{
		FScopeLock Lock(&Ship->CommandLock);
		Ship->CarrySnapshot.Generation = Generation;
		Ship->CarrySnapshot.States = TArray<FFlightCarryState>(States);
	}

END_DEFINE_SPEC(FFlightShipCarrySpec)

void FFlightShipCarrySpec::Define()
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

	It("hands carries to the physics command with serials", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector(10.0, 0.0, 0.0), 5.f);
		Ship->SetCarryVelocity(TEXT("B"), FVector(0.0, 20.0, 0.0), 7.f);
		TickShip(1.f / 60.f);

		AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("two reasons reach the command"), Command.Carries.Num(), 2);
		const FFlightCarryCommand* A = FindCarry(Command.Carries, TEXT("A"));
		const FFlightCarryCommand* B = FindCarry(Command.Carries, TEXT("B"));
		if (!TestNotNull(TEXT("A's entry"), A) || !TestNotNull(TEXT("B's entry"), B))
		{
			return;
		}
		TestEqual(TEXT("A's target"), A->TargetMs, FVector(10.0, 0.0, 0.0));
		TestEqual(TEXT("A's rate"), A->RateMs2, 5.f);
		TestEqual(TEXT("B's target"), B->TargetMs, FVector(0.0, 20.0, 0.0));
		TestEqual(TEXT("B's rate"), B->RateMs2, 7.f);
		TestTrue(TEXT("the reasons have distinct serials"), A->Serial != B->Serial);
		TestEqual(TEXT("A appears once"), CountCarries(Command.Carries, TEXT("A")), 1);
		const uint32 SerialA = A->Serial;

		// Setting a set reason again changes only its target and rate: the serial stays.
		Ship->SetCarryVelocity(TEXT("A"), FVector(30.0, 0.0, 0.0), 9.f);
		TickShip(1.f / 60.f);
		Command = StoredCommand();
		TestEqual(TEXT("still two reasons"), Command.Carries.Num(), 2);
		A = FindCarry(Command.Carries, TEXT("A"));
		if (!TestNotNull(TEXT("A's entry again"), A))
		{
			return;
		}
		TestTrue(TEXT("A's serial is unchanged"), A->Serial == SerialA);
		TestEqual(TEXT("A's new target"), A->TargetMs, FVector(30.0, 0.0, 0.0));
		TestEqual(TEXT("A's new rate"), A->RateMs2, 9.f);
		TestEqual(TEXT("A still appears once"), CountCarries(Command.Carries, TEXT("A")), 1);

		// A clear and a set before any tick: the reason starts anew with a new serial, so the two are never merged.
		Ship->ClearCarryVelocity(TEXT("A"));
		Ship->SetCarryVelocity(TEXT("A"), FVector(40.0, 0.0, 0.0), 3.f);
		TickShip(1.f / 60.f);
		Command = StoredCommand();
		A = FindCarry(Command.Carries, TEXT("A"));
		if (!TestNotNull(TEXT("A's entry after the clear and set"), A))
		{
			return;
		}
		TestTrue(TEXT("the clear and set gave a new serial"), A->Serial != SerialA);
		TestEqual(TEXT("A's target after the new set"), A->TargetMs, FVector(40.0, 0.0, 0.0));
		TestEqual(TEXT("A's rate after the new set"), A->RateMs2, 3.f);
		TestEqual(TEXT("A still appears once after the new set"), CountCarries(Command.Carries, TEXT("A")), 1);
	});

	It("drops a cleared reason from the command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector(10.0, 0.0, 0.0), 5.f);
		Ship->SetCarryVelocity(TEXT("B"), FVector(0.0, 20.0, 0.0), 7.f);
		TickShip(1.f / 60.f);
		TestEqual(TEXT("both reasons first"), StoredCommand().Carries.Num(), 2);

		Ship->ClearCarryVelocity(TEXT("A"));
		TickShip(1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestEqual(TEXT("one reason left"), Command.Carries.Num(), 1);
		TestNull(TEXT("A is gone"), FindCarry(Command.Carries, TEXT("A")));
		TestNotNull(TEXT("B is kept"), FindCarry(Command.Carries, TEXT("B")));
	});

	It("ReleaseCarryVelocity drops the reason and hands a new glide to the same command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector(10.0, 0.0, 0.0), 5.f);
		TickShip(1.f / 60.f);
		const uint32 SerialBefore = StoredCommand().GlideSerial;

		Ship->ReleaseCarryVelocity(TEXT("A"), 360.f);
		TickShip(1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestNull(TEXT("A is gone"), FindCarry(Command.Carries, TEXT("A")));
		TestTrue(TEXT("a new glide serial"), Command.GlideSerial != SerialBefore);
		TestEqual(TEXT("the glide's rate"), Command.GlideRateMs2, 360.f);

		Ship->SetCarryVelocity(TEXT("B"), FVector(10.0, 0.0, 0.0), 5.f);
		Ship->ReleaseCarryVelocity(TEXT("B"), std::numeric_limits<float>::quiet_NaN());
		Ship->ReleaseCarryVelocity(TEXT("B"), 0.f);
		TickShip(1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Unarmed = StoredCommand();
		TestNull(TEXT("B is gone"), FindCarry(Unarmed.Carries, TEXT("B")));
		TestTrue(TEXT("no glide for a NaN or zero rate"), Unarmed.GlideSerial == Command.GlideSerial);
	});

	It("logs a clear of an unknown reason once", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// As ClearFOVOverride: the log remembers reasons for the whole process, so this one is unique to the run.
		const FName Typo = FlightShipTest::UniqueReason(TEXT("CarryTypo"));
		const FString TypoLine = FString::Printf(TEXT("ClearCarryVelocity: no carry velocity for reason '%s'"), *Typo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->ClearCarryVelocity(Typo);
		Ship->ClearCarryVelocity(Typo);
		TestEqual(TEXT("two clears of the same unknown reason log one line"),
			Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->SetCarryVelocity(TEXT("A"), FVector(1.0, 0.0, 0.0), 1.f);
		Ship->ClearCarryVelocity(TEXT("A"));
		TestEqual(TEXT("clearing a set reason logs nothing"),
			Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearCarryVelocity:")).Num(), 1);
	});

	It("GetCarryTarget returns the commanded values, and false after a clear", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FVector Target = FVector::ZeroVector;
		float Rate = 0.f;
		TestFalse(TEXT("a reason that is not set"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));

		Ship->SetCarryVelocity(TEXT("A"), FVector(12.0, 3.0, -4.0), 4.f);
		TestTrue(TEXT("a set reason"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));
		TestEqual(TEXT("the commanded target"), Target, FVector(12.0, 3.0, -4.0));
		TestEqual(TEXT("the commanded rate"), Rate, 4.f);

		Ship->ClearCarryVelocity(TEXT("A"));
		TestFalse(TEXT("false after the clear"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));
	});

	It("GetCarrySnapshot returns the same values as the single getters, and its total equals the sum of its map", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector::ZeroVector, 0.f);
		Ship->SetCarryVelocity(TEXT("B"), FVector::ZeroVector, 0.f);
		Ship->SetCarryVelocity(TEXT("C"), FVector::ZeroVector, 0.f);
		TickShip(1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		// A and B have been published; C is set but has no published value yet, so the same filter reads it as zero.
		InjectSnapshot(Command.CarryGeneration,
			{
				MakeCarryState(TEXT("A"), SerialOf(TEXT("A")), FVector(100.0, 0.0, 0.0)),
				MakeCarryState(TEXT("B"), SerialOf(TEXT("B")), FVector(0.0, 50.0, 0.0)),
			});

		TestEqual(TEXT("A's getter"), Ship->GetCarryVelocity(TEXT("A")), FVector(100.0, 0.0, 0.0));
		TestEqual(TEXT("B's getter"), Ship->GetCarryVelocity(TEXT("B")), FVector(0.0, 50.0, 0.0));
		TestEqual(TEXT("C has no published value"), Ship->GetCarryVelocity(TEXT("C")), FVector::ZeroVector);
		TestEqual(TEXT("the single getters add up"), Ship->GetTotalCarryVelocity(), FVector(100.0, 50.0, 0.0));

		TMap<FName, FVector> ByReason;
		FVector Total = FVector::ZeroVector;
		Ship->GetCarrySnapshot(ByReason, Total);
		TestEqual(TEXT("one entry per set reason"), ByReason.Num(), 3);
		const FVector* SnapshotA = ByReason.Find(TEXT("A"));
		const FVector* SnapshotB = ByReason.Find(TEXT("B"));
		const FVector* SnapshotC = ByReason.Find(TEXT("C"));
		if (!TestNotNull(TEXT("A in the map"), SnapshotA) || !TestNotNull(TEXT("B in the map"), SnapshotB)
			|| !TestNotNull(TEXT("C in the map"), SnapshotC))
		{
			return;
		}
		TestEqual(TEXT("A in the map equals A's getter"), *SnapshotA, Ship->GetCarryVelocity(TEXT("A")));
		TestEqual(TEXT("B in the map equals B's getter"), *SnapshotB, Ship->GetCarryVelocity(TEXT("B")));
		TestEqual(TEXT("C in the map equals C's getter"), *SnapshotC, Ship->GetCarryVelocity(TEXT("C")));

		FVector SumOfMap = FVector::ZeroVector;
		for (const TPair<FName, FVector>& Pair : ByReason)
		{
			SumOfMap += Pair.Value;
		}
		TestEqual(TEXT("the total equals the sum of the map"), Total, SumOfMap);
		TestEqual(TEXT("the total equals the single getters' total"), Total, Ship->GetTotalCarryVelocity());
	});

	It("getters follow the published snapshot", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector::ZeroVector, 0.f);
		TickShip(1.f / 60.f);
		const uint32 Generation = StoredCommand().CarryGeneration;
		const uint32 SerialA = SerialOf(TEXT("A"));

		InjectSnapshot(Generation, {MakeCarryState(TEXT("A"), SerialA, FVector(100.0, 0.0, 0.0))});
		TestEqual(TEXT("A shows the published value"), Ship->GetCarryVelocity(TEXT("A")), FVector(100.0, 0.0, 0.0));
		TestEqual(TEXT("the total shows it"), Ship->GetTotalCarryVelocity(), FVector(100.0, 0.0, 0.0));

		// A clear reads zero at once, before any physics step publishes.
		Ship->ClearCarryVelocity(TEXT("A"));
		TestEqual(TEXT("A reads zero at once"), Ship->GetCarryVelocity(TEXT("A")), FVector::ZeroVector);
		TestEqual(TEXT("the total reads zero at once"), Ship->GetTotalCarryVelocity(), FVector::ZeroVector);

		// Set again: the snapshot's old serial is stale, so the getter stays zero until physics publishes the new one.
		Ship->SetCarryVelocity(TEXT("A"), FVector::ZeroVector, 0.f);
		TestTrue(TEXT("the new serial differs from the published one"), SerialOf(TEXT("A")) != SerialA);
		TestEqual(TEXT("the old snapshot's serial reads zero"), Ship->GetCarryVelocity(TEXT("A")), FVector::ZeroVector);

		TickShip(1.f / 60.f);
		InjectSnapshot(Generation, {MakeCarryState(TEXT("A"), SerialOf(TEXT("A")), FVector(0.0, 200.0, 0.0))});
		TestEqual(TEXT("the new serial's published value shows"), Ship->GetCarryVelocity(TEXT("A")), FVector(0.0, 200.0, 0.0));
	});

	It("ResetTo clears the carried velocities and starts a new generation", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector::ZeroVector, 0.f);
		Ship->SetCarryVelocity(TEXT("B"), FVector::ZeroVector, 0.f);
		TickShip(1.f / 60.f);
		const uint32 OldGeneration = StoredCommand().CarryGeneration;
		const uint32 OldSerialA = SerialOf(TEXT("A"));
		InjectSnapshot(OldGeneration,
			{
				MakeCarryState(TEXT("A"), OldSerialA, FVector(100.0, 0.0, 0.0)),
				MakeCarryState(TEXT("B"), SerialOf(TEXT("B")), FVector(0.0, 50.0, 0.0)),
			});
		TestEqual(TEXT("the snapshot is live first"), Ship->GetTotalCarryVelocity(), FVector(100.0, 50.0, 0.0));

		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("A reads zero before any tick"), Ship->GetCarryVelocity(TEXT("A")), FVector::ZeroVector);
		TestEqual(TEXT("the total reads zero before any tick"), Ship->GetTotalCarryVelocity(), FVector::ZeroVector);
		FVector Target = FVector::ZeroVector;
		float Rate = 0.f;
		TestFalse(TEXT("no target survives"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));
		AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestTrue(TEXT("the command list is empty"), Command.Carries.IsEmpty());
		TestTrue(TEXT("the command's generation changed"), Command.CarryGeneration != OldGeneration);

		// A late publish of the old generation stays zero, even once a reason is set again.
		Ship->SetCarryVelocity(TEXT("A"), FVector::ZeroVector, 0.f);
		InjectSnapshot(OldGeneration, {MakeCarryState(TEXT("A"), OldSerialA, FVector(100.0, 0.0, 0.0))});
		TestEqual(TEXT("the old generation's snapshot stays zero"), Ship->GetCarryVelocity(TEXT("A")), FVector::ZeroVector);

		TickShip(1.f / 60.f);
		Command = StoredCommand();
		TestTrue(TEXT("the command's generation is still the new one"), Command.CarryGeneration != OldGeneration);
		// The new generation's publish shows.
		InjectSnapshot(Command.CarryGeneration, {MakeCarryState(TEXT("A"), SerialOf(TEXT("A")), FVector(5.0, 0.0, 0.0))});
		TestEqual(TEXT("the new generation's snapshot shows"), Ship->GetCarryVelocity(TEXT("A")), FVector(5.0, 0.0, 0.0));
	});

	It("TeleportTo keeps the carried velocities and the published snapshot", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetCarryVelocity(TEXT("A"), FVector(10.0, 0.0, 0.0), 5.f);
		TickShip(1.f / 60.f);
		const uint32 Generation = StoredCommand().CarryGeneration;
		const uint32 SerialA = SerialOf(TEXT("A"));
		InjectSnapshot(Generation, {MakeCarryState(TEXT("A"), SerialA, FVector(100.0, 0.0, 0.0))});

		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.0, 0.0, 0.0)));
		TestEqual(TEXT("the published value is kept"), Ship->GetCarryVelocity(TEXT("A")), FVector(100.0, 0.0, 0.0));
		FVector Target = FVector::ZeroVector;
		float Rate = 0.f;
		TestTrue(TEXT("the target is kept"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));
		TestEqual(TEXT("the kept target"), Target, FVector(10.0, 0.0, 0.0));

		TickShip(1.f / 60.f);
		const FFlightCarryCommand* A = FindCarry(StoredCommand().Carries, TEXT("A"));
		if (!TestNotNull(TEXT("the command still carries A"), A))
		{
			return;
		}
		TestTrue(TEXT("the serial is kept"), A->Serial == SerialA);
	});

	It("the speed override: the reason set last wins, a clear falls back, and it survives ResetTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		float Speed = 0.f;
		float Rate = 0.f;
		Ship->SetSpeedOverride(TEXT("A"), 60.f, 446.f);
		Ship->SetSpeedOverride(TEXT("B"), 120.f, 500.f);
		TickShip(1.f / 60.f);
		AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestTrue(TEXT("the hold is on"), Command.Command.bSpeedHold);
		TestEqual(TEXT("B's speed applies"), Command.Command.SpeedHoldMs, 120.f);
		TestEqual(TEXT("B's rate applies"), Command.Command.SpeedHoldRateMs2, 500.f);
		TestTrue(TEXT("the getter sees an override"), Ship->GetSpeedOverride(Speed, Rate));
		TestEqual(TEXT("the getter's speed"), Speed, 120.f);
		TestEqual(TEXT("the getter's rate"), Rate, 500.f);

		// Setting A again makes it the last one, so it applies.
		Ship->SetSpeedOverride(TEXT("A"), 80.f, 300.f);
		TickShip(1.f / 60.f);
		Command = StoredCommand();
		TestEqual(TEXT("A's speed applies after setting it again"), Command.Command.SpeedHoldMs, 80.f);
		TestEqual(TEXT("A's rate applies after setting it again"), Command.Command.SpeedHoldRateMs2, 300.f);

		// Clearing the active reason falls back to B.
		Ship->ClearSpeedOverride(TEXT("A"));
		TickShip(1.f / 60.f);
		Command = StoredCommand();
		TestTrue(TEXT("still holding"), Command.Command.bSpeedHold);
		TestEqual(TEXT("B's speed applies again"), Command.Command.SpeedHoldMs, 120.f);
		TestEqual(TEXT("B's rate applies again"), Command.Command.SpeedHoldRateMs2, 500.f);

		// ResetTo keeps the overrides, like the FOV overrides.
		Ship->ResetTo(FTransform::Identity);
		TestTrue(TEXT("the getter survives ResetTo"), Ship->GetSpeedOverride(Speed, Rate));
		TestEqual(TEXT("the speed survives ResetTo"), Speed, 120.f);
		TickShip(1.f / 60.f);
		Command = StoredCommand();
		TestTrue(TEXT("the hold survives ResetTo"), Command.Command.bSpeedHold);
		TestEqual(TEXT("the held speed after ResetTo"), Command.Command.SpeedHoldMs, 120.f);
		TestEqual(TEXT("the held rate after ResetTo"), Command.Command.SpeedHoldRateMs2, 500.f);

		Ship->ClearSpeedOverride(TEXT("B"));
		TickShip(1.f / 60.f);
		TestFalse(TEXT("no override left"), Ship->GetSpeedOverride(Speed, Rate));
		TestFalse(TEXT("the hold is off"), StoredCommand().Command.bSpeedHold);
	});

	It("ignores non-finite setter arguments", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const double NotANumber = std::numeric_limits<double>::quiet_NaN();
		const double Infinity = std::numeric_limits<double>::infinity();
		const float NotANumberF = std::numeric_limits<float>::quiet_NaN();
		const float InfinityF = std::numeric_limits<float>::infinity();
		AddExpectedMessage(TEXT("SetCarryVelocity:"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4, /*IsRegex=*/false);
		AddExpectedMessage(TEXT("SetSpeedOverride:"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4, /*IsRegex=*/false);
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->SetCarryVelocity(TEXT("A"), FVector(NotANumber, 0.0, 0.0), 1.f);
		Ship->SetCarryVelocity(TEXT("A"), FVector(Infinity, 0.0, 0.0), 1.f);
		Ship->SetCarryVelocity(TEXT("A"), FVector(1.0, 0.0, 0.0), NotANumberF);
		Ship->SetCarryVelocity(TEXT("A"), FVector(1.0, 0.0, 0.0), InfinityF);
		Ship->SetSpeedOverride(TEXT("B"), NotANumberF, 1.f);
		Ship->SetSpeedOverride(TEXT("B"), InfinityF, 1.f);
		Ship->SetSpeedOverride(TEXT("B"), 1.f, NotANumberF);
		Ship->SetSpeedOverride(TEXT("B"), 1.f, InfinityF);

		// The automation framework downgrades a Warning it expects to Verbose before the log devices see it
		// (AutomationTest.cpp, FAutomationTestMessageFilter::SerializeRecord); AddExpectedMessage above pins the count,
		// and the capture pins that each argument was ignored once and that nothing warned.
		TestEqual(TEXT("one ignored carry argument per Warning"),
			Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("SetCarryVelocity:")).Num(), 4);
		TestEqual(TEXT("one ignored speed override argument per Warning"),
			Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("SetSpeedOverride:")).Num(), 4);
		TestEqual(TEXT("no unexpected carry warning"),
			Capture.LinesContaining(ELogVerbosity::Warning, TEXT("SetCarryVelocity:")).Num(), 0);
		TestEqual(TEXT("no unexpected speed override warning"),
			Capture.LinesContaining(ELogVerbosity::Warning, TEXT("SetSpeedOverride:")).Num(), 0);
		FVector Target = FVector::ZeroVector;
		float Rate = 0.f;
		TestFalse(TEXT("no carry was stored"), Ship->GetCarryTarget(TEXT("A"), Target, Rate));
		float Speed = 0.f;
		TestFalse(TEXT("no speed override was stored"), Ship->GetSpeedOverride(Speed, Rate));

		TickShip(1.f / 60.f);
		const AFlightShipPawn::FPhysicsCommand Command = StoredCommand();
		TestTrue(TEXT("the command has no carries"), Command.Carries.IsEmpty());
		TestFalse(TEXT("the command has no speed hold"), Command.Command.bSpeedHold);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
