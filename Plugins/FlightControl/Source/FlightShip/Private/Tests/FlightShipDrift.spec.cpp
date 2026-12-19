#include "Misc/AutomationTest.h"

#include <limits>

#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FlightChaseArmComponent.h"
#include "FlightControlMath.h"
#include "FlightControlTuning.h"
#include "FlightCoreMath.h"
#include "FlightDriftLink.h"
#include "FlightShipEvents.h"
#include "FlightShipTestListener.h"
#include "FlightShipTestWorld.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/ScopeLock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipDriftSpec, "FlightControl.Ship.Drift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;
	UFlightShipTestListener* Listener = nullptr;

	void TickShip(float Dt)
	{
		FlightShipTest::TickShip(Ship, Dt);
	}

	void Input(const FFlightRawInput& Raw, float Seconds)
	{
		FlightShipTest::Input(Ship, Raw, Seconds);
	}

	/** Writes State into the pawn's snapshot as Generation, with ArcRateDegS as the step's arc, as EndStep would. */
	void InjectSnapshot(const FFlightDriftState& State, uint32 Generation, float ArcRateDegS = 0.f)
	{
		FScopeLock Lock(&Ship->CommandLock);
		Ship->DriftSnapshot.State = State;
		Ship->DriftSnapshot.Generation = Generation;
		Ship->DriftSnapshot.TargetArcRateDegS = ArcRateDegS;
	}

	/** The flight generation the pawn asks the physics thread for, read under the command lock. */
	uint32 RequestGeneration()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->DriftRequests.Generation;
	}

	/** A snapshot counting DriftEdges drift edges and Boosts boosts of BoostLevel, as Generation. */
	void InjectSnapshot(uint32 Generation, int32 DriftEdges, int32 Boosts = 0, int32 BoostLevel = 0)
	{
		FFlightDriftState State;
		State.DriftTransitions = DriftEdges;
		State.BoostCount = Boosts;
		State.LastBoostLevel = BoostLevel;
		InjectSnapshot(State, Generation);
	}

	/** The pawn's pending grip-loss seconds, read under the command lock as the physics thread would. */
	float PendingGripLossSeconds()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->DriftRequests.PendingGripLossSeconds;
	}

	/** Whether the command the physics thread will fly says the handbrake's release was a block's, read under the lock. */
	bool HandbrakeCancelled()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->PhysicsCommand.bHandbrakeCancelled;
	}

	/** The whole hand-off the physics thread will fly next, copied under the lock as physics copies it. */
	AFlightShipPawn::FPhysicsCommand StoredCommand()
	{
		FScopeLock Lock(&Ship->CommandLock);
		return Ship->PhysicsCommand;
	}

	/**
	 * The bare test ship has no mesh and so no physics body. The engine's cube gives it one, so the body's velocity
	 * and yaw rate (the slip's and the camera roll's inputs) can be set and read without physics.
	 */
	bool GiveBodyPhysics()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube) || !Ship || !Ship->GetBody())
		{
			return false;
		}
		Ship->GetBody()->SetStaticMesh(Cube);
		return TestTrue(TEXT("body has a physics body"), Ship->GetBody()->HasValidPhysicsState());
	}

	/** A 3 s right turn at the tuning's yaw rate: past the deadzone and settled at CameraRollMax. */
	bool TickRightTurn()
	{
		if (!GiveBodyPhysics())
		{
			return false;
		}
		Ship->DispatchBeginPlay();
		Ship->GetBody()->SetPhysicsAngularVelocityInDegrees(FVector(0.0, 0.0, Ship->GetControlParams().TurnRate));
		TickShip(3.f);
		return true;
	}

	/** Binds all five of the ship's events to Observer. */
	void BindListener(UFlightShipTestListener* Observer)
	{
		Ship->OnContact.AddDynamic(Observer, &UFlightShipTestListener::OnContact);
		Ship->OnReset.AddDynamic(Observer, &UFlightShipTestListener::OnReset);
		Ship->OnAfterburnerChanged.AddDynamic(Observer, &UFlightShipTestListener::OnAfterburnerChanged);
		Ship->OnDriftChanged.AddDynamic(Observer, &UFlightShipTestListener::OnDriftChanged);
		Ship->OnDriftBoost.AddDynamic(Observer, &UFlightShipTestListener::OnDriftBoost);
	}

	/** A second observer of the ship, bound after the spec's own Listener (so called after it). */
	UFlightShipTestListener* AddObserver()
	{
		UFlightShipTestListener* Observer = NewObject<UFlightShipTestListener>(Ship);
		BindListener(Observer);
		return Observer;
	}

	/** The events Observer received, in the order they fired, against Expected. */
	void ExpectEventOrder(const TCHAR* What, const UFlightShipTestListener& Observer, const std::initializer_list<FString>& Expected)
	{
		const TArray<FString> ExpectedEvents = Expected;
		TestEqual(*FString::Printf(TEXT("%s: event count"), What), Observer.EventOrder.Num(), ExpectedEvents.Num());
		for (int32 Index = 0; Index < ExpectedEvents.Num() && Index < Observer.EventOrder.Num(); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("%s: event %d"), What, Index), Observer.EventOrder[Index], ExpectedEvents[Index]);
		}
	}

	/** The spec's own Listener's events in the order they fired against Expected. */
	void ExpectEventOrder(const TCHAR* What, const std::initializer_list<FString>& Expected)
	{
		ExpectEventOrder(What, *Listener, Expected);
	}

	/** One injected transition ticked in: gameplay has received OnDriftChanged(true), and nothing else is pending. */
	void GivenReportedDrift()
	{
		InjectSnapshot(0, 1);
		TickShip(0.016f);
		TestEqual(TEXT("one drift event to start from"), Listener->DriftCount, 1);
		Listener->EventOrder.Reset();
	}

END_DEFINE_SPEC(FFlightShipDriftSpec)

void FFlightShipDriftSpec::Define()
{
	BeforeEach([this]()
	{
		// The same bare world as the pawn spec, with its actors initialized for play: this spec dispatches hits
		// through OnComponentHit, and a delegate's UFUNCTION (OnMeshHit) runs only once the world's actors are.
		World = FlightShipTest::CreateWorld();
		FlightShipTest::InitializeActorsForPlay(World);
		Ship = FlightShipTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Listener = NewObject<UFlightShipTestListener>(Ship);
		BindListener(Listener);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		Listener = nullptr;
	});

	It("sends OnDriftChanged(true) for a snapshot with one transition", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		InjectSnapshot(0, 1);
		TickShip(0.016f);
		TestEqual(TEXT("drift events"), Listener->DriftCount, 1);
		if (Listener->DriftStates.Num() == 1)
		{
			TestTrue(TEXT("drifting"), Listener->DriftStates[0]);
		}
	});

	It("sends both changes of a snapshot with two transitions, true then false", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		InjectSnapshot(0, 2);
		TickShip(0.016f);
		TestEqual(TEXT("drift events"), Listener->DriftCount, 2);
		if (Listener->DriftStates.Num() == 2)
		{
			TestTrue(TEXT("drift on first"), Listener->DriftStates[0]);
			TestFalse(TEXT("drift off second"), Listener->DriftStates[1]);
		}
	});

	It("an afterburner handler's reset closes the drift and drops the frame's queued false", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		GivenReportedDrift();

		// This frame lights the afterburner and carries a queued drift(false): the snapshot's second transition.
		Listener->ResetTarget = Ship;
		Listener->bResetOnAfterburner = true;
		InjectSnapshot(0, 2);
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = true;
		Input(Raw, 0.016f);
		// The lit handler's reset closed the seen drift before OnReset (the reset says the afterburner went out
		// again), and the queued drift(false), already overtaken by that close, was not sent.
		ExpectEventOrder(TEXT("the afterburner's reset"),
			{ TEXT("afterburner lit"), TEXT("afterburner out"), TEXT("drift off"), TEXT("reset") });
		TestEqual(TEXT("drift events after the reset"), Listener->DriftCount, 2);
	});

	It("a drift handler's reset closes the drift it just opened and drops the batch's queued false", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		// Gameplay received true and then the drift's end: the reporter's cursor is false, so the next batch can be
		// read as a true->false pair.
		GivenReportedDrift();
		InjectSnapshot(0, 2);
		TickShip(0.016f);
		TestEqual(TEXT("the drift closed before the case"), Listener->DriftCount, 2);
		Listener->EventOrder.Reset();

		// A true->false batch, and the true's handler resets: the reset closes what gameplay was just told
		// (drift(false), then OnReset), and the queued false is not sent.
		Listener->ResetTarget = Ship;
		Listener->bResetOnDriftChanged = true;
		InjectSnapshot(0, 4);
		TickShip(0.016f);
		ExpectEventOrder(TEXT("the drift handler's reset"), { TEXT("drift on"), TEXT("drift off"), TEXT("reset") });
	});

	It("a boost handler's reset closes the drift and nothing stale comes after the reset", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		GivenReportedDrift();

		// One unseen boost with its charge, no new drift edges: the boost event alone in the batch.
		FFlightDriftState State;
		State.DriftTransitions = 1;
		State.BoostCount = 1;
		State.LastBoostLevel = 2;
		InjectSnapshot(State, 0);
		Listener->ResetTarget = Ship;
		Listener->bResetOnBoost = true;
		TickShip(0.016f);
		// The boost's handler reset the flight: the reset closed the reported drift, and the batch had nothing
		// before or after the boost to send.
		ExpectEventOrder(TEXT("the boost handler's reset"), { TEXT("boost"), TEXT("drift off"), TEXT("reset") });
		TestEqual(TEXT("the boost's level"), Listener->LastBoostLevel, 2);
	});

	It("a drift handler's reset reaches every observer as true, false, reset, and nothing after", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		UFlightShipTestListener* Other = AddObserver();
		// The first observer resets the ship when told the drift began; the second is called after it, in the same
		// broadcast, so it must still hear the true before the reset's false.
		Listener->ResetTarget = Ship;
		Listener->bResetOnDriftChanged = true;
		const auto ExpectBoth = [this, Other](const TCHAR* When)
		{
			ExpectEventOrder(*FString::Printf(TEXT("the resetting observer %s"), When), *Listener,
				{ TEXT("drift on"), TEXT("drift off"), TEXT("reset") });
			ExpectEventOrder(*FString::Printf(TEXT("the second observer %s"), When), *Other,
				{ TEXT("drift on"), TEXT("drift off"), TEXT("reset") });
		};

		InjectSnapshot(0, 1);
		TickShip(0.016f);
		ExpectBoth(TEXT("after the tick"));
		TestFalse(TEXT("the reset closed the drift in the readout"), Ship->GetTelemetry().bDrifting);

		// The old-generation snapshot is still waiting: it must give no event, so the drift stays closed.
		TickShip(0.016f);
		ExpectBoth(TEXT("after one more tick"));
	});

	It("a reset from the handler of ResetTo's own afterburner-out still closes the drift before either reset", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		GivenReportedDrift();
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = true;
		Input(Raw, 0.016f);
		TestTrue(TEXT("the afterburner is lit"), Listener->AfterburnerStates.Num() == 1 && Listener->AfterburnerStates[0]);
		// The input stays off from here, so no tick relights the afterburner.
		Ship->SetDebugInputOverride(false, FFlightRawInput());

		UFlightShipTestListener* Other = AddObserver();
		Listener->EventOrder.Reset();
		// Told the afterburner went out, the first observer resets the ship once more, from inside the first reset.
		Listener->ResetTarget = Ship;
		Listener->bResetOnAfterburner = true;
		const auto ExpectBoth = [this, Other](const TCHAR* When)
		{
			ExpectEventOrder(*FString::Printf(TEXT("the resetting observer %s"), When), *Listener,
				{ TEXT("afterburner out"), TEXT("drift off"), TEXT("reset"), TEXT("reset") });
			ExpectEventOrder(*FString::Printf(TEXT("the second observer %s"), When), *Other,
				{ TEXT("afterburner out"), TEXT("drift off"), TEXT("reset"), TEXT("reset") });
		};

		Ship->ResetTo(FTransform::Identity);
		ExpectBoth(TEXT("after the reset"));

		TickShip(0.016f);
		ExpectBoth(TEXT("after one more tick"));
	});

	It("ResetTo on a drifting ship closes with drift(false) before OnReset and old snapshots give nothing", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		GivenReportedDrift();
		TestTrue(TEXT("reported drifting before the reset"), Ship->GetTelemetry().bDrifting);

		// An uncollected old-generation snapshot waits in the pawn (never stepped since): after the reset it must
		// not replay.
		InjectSnapshot(0, 3);
		Listener->EventOrder.Reset();
		Ship->ResetTo(FTransform::Identity);
		ExpectEventOrder(TEXT("the reset's events"), { TEXT("drift off"), TEXT("reset") });
		TestFalse(TEXT("telemetry no longer drifting"), Ship->GetTelemetry().bDrifting);
		TestEqual(TEXT("telemetry charge cleared"), Ship->GetTelemetry().DriftCharge, 0.f);

		// Ticking with the old snapshot still there: another generation's transitions never replay, and the event
		// order stays what the reset left.
		TickShip(0.016f);
		TickShip(0.016f);
		TestEqual(TEXT("no drift after the reset"), Listener->DriftCount, 2);
		ExpectEventOrder(TEXT("nothing after the reset"), { TEXT("drift off"), TEXT("reset") });
	});

	It("ResetTo on a ship that never drifted fires only OnReset", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->ResetTo(FTransform::Identity);
		ExpectEventOrder(TEXT("only the reset"), { TEXT("reset") });
		TestEqual(TEXT("no drift event"), Listener->DriftCount, 0);
	});

	It("TeleportTo keeps the drift its state already reported and stays silent", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		GivenReportedDrift();

		Ship->TeleportTo(FTransform(FRotator(0.0, 30.0, 0.0), FVector(400.0, 0.0, 0.0)));
		TickShip(0.016f);
		// No event: the teleport does not touch the drift, and the snapshot has nothing uncollected.
		ExpectEventOrder(TEXT("no events"), { });
		TestTrue(TEXT("still reported drifting"), Ship->GetTelemetry().bDrifting);
	});

	It("SuspendGrip leaves grip-loss seconds for the physics thread", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestEqual(TEXT("nothing pending to start"), PendingGripLossSeconds(), 0.f);
		Ship->SuspendGrip(1.f);
		TestEqual(TEXT("one second pending"), PendingGripLossSeconds(), 1.f);
		// A later request merges by max, and a NaN or a negative can neither corrupt nor clear what is waiting.
		Ship->SuspendGrip(2.f);
		TestEqual(TEXT("the larger of the two"), PendingGripLossSeconds(), 2.f);
		Ship->SuspendGrip(std::numeric_limits<float>::quiet_NaN());
		TestEqual(TEXT("NaN ignored"), PendingGripLossSeconds(), 2.f);
		Ship->SuspendGrip(-1.f);
		TestEqual(TEXT("negative ignored"), PendingGripLossSeconds(), 2.f);
	});

	It("ReportContact costs grip like a hit", [this]()
	{
		if (!Ship) return;
		Ship->ReportContact(FFlightContactEvent());
		TestEqual(TEXT("the contact's grip loss pending"), PendingGripLossSeconds(),
			Ship->GetControlParams().ContactGripLossSeconds, 1e-4f);
	});

	It("a body hit asks for the contact grip loss", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		// OnMeshHit is bound in BeginPlay; the bare world has not begun play, so dispatch it by hand.
		Ship->DispatchBeginPlay();
		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		TestEqual(TEXT("the contact's grip loss pending"), PendingGripLossSeconds(),
			Ship->GetControlParams().ContactGripLossSeconds, 1e-4f);
	});

	It("a body hit whose handler resets the ship leaves no grip loss pending", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->DispatchBeginPlay();
		// OnMeshHit asks for the grip loss before it tells the game, so the handler's reset takes the request back; asked
		// after the broadcast, the fresh life would start with the contact's grip loss.
		Listener->ResetTarget = Ship;
		Listener->bResetOnContact = true;
		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		ExpectEventOrder(TEXT("the hit's reset"), { TEXT("contact"), TEXT("reset") });
		TestEqual(TEXT("no grip loss pending after the reset"), PendingGripLossSeconds(), 0.f);
	});

	It("a contact handler's reset reaches every observer as contact, drift off, reset, and nothing after", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->DispatchBeginPlay();
		GivenReportedDrift();
		UFlightShipTestListener* Other = AddObserver();
		// The first listener resets the ship when told of the contact; the second, bound after it, is called in the
		// same OnContact broadcast, so it must hear the hit before the reset's drift-off and reset.
		Listener->ResetTarget = Ship;
		Listener->bResetOnContact = true;
		const auto ExpectBoth = [this, Other](const TCHAR* When)
		{
			ExpectEventOrder(*FString::Printf(TEXT("the resetting listener %s"), When), *Listener,
				{ TEXT("contact"), TEXT("drift off"), TEXT("reset") });
			ExpectEventOrder(*FString::Printf(TEXT("the second listener %s"), When), *Other,
				{ TEXT("contact"), TEXT("drift off"), TEXT("reset") });
		};

		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		ExpectBoth(TEXT("after the hit"));
		TestEqual(TEXT("no grip loss pending after the reset"), PendingGripLossSeconds(), 0.f);

		// The reset's notifications are flushed and the old-generation snapshot has nothing left: no more events.
		TickShip(0.016f);
		ExpectBoth(TEXT("after one more tick"));
	});

	It("ResetTo drops the grip loss SuspendGrip asked for", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SuspendGrip(1.f);
		TestEqual(TEXT("one second pending"), PendingGripLossSeconds(), 1.f);
		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("nothing pending after the reset"), PendingGripLossSeconds(), 0.f);
	});

	It("the command says the handbrake was cancelled while a block holds it, held or released", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.bHandbrake = true;
		Input(Raw, 0.1f);
		TestFalse(TEXT("held and not blocked: not cancelled"), HandbrakeCancelled());

		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Handbrake));
		Input(Raw, 0.1f);
		TestTrue(TEXT("held and blocked: cancelled"), HandbrakeCancelled());

		// The player's thumb off the button changes nothing while the block stays: the block is the whole rule, not
		// the held-then-dropped edge of the raw input.
		Raw.bHandbrake = false;
		Input(Raw, 0.1f);
		TestTrue(TEXT("released and blocked: cancelled"), HandbrakeCancelled());

		Ship->UnblockInput(TEXT("Dialogue"));
		Input(Raw, 0.1f);
		TestFalse(TEXT("released again once unblocked: not cancelled"), HandbrakeCancelled());
	});

	It("ResetTo clears the cancelled flag with the rest of the stored command", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.bHandbrake = true;
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Handbrake));
		Input(Raw, 0.1f);
		TestTrue(TEXT("cancelled before the reset"), HandbrakeCancelled());

		Ship->ResetTo(FTransform::Identity);
		TestFalse(TEXT("not cancelled after the reset"), HandbrakeCancelled());
	});

	It("a blocked handbrake's release is still cancelled after two ticks, and the law grants no boost for it", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// The race the pawn can fly while the game ticks faster than the 120 Hz physics: the held-and-blocked tick
		// publishes the cancellation, the player releases before the next tick, and the second tick overwrites what
		// physics has not read yet. Both ticks land before anything reads the hand-off, as the race does.
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Handbrake));
		FFlightRawInput Raw;
		Raw.bHandbrake = true;
		Raw.Throttle = 1.f;
		Input(Raw, 0.016f);
		Raw.bHandbrake = false;
		Input(Raw, 0.016f);

		const AFlightShipPawn::FPhysicsCommand Stored = StoredCommand();
		TestTrue(TEXT("the release the block is still on is cancelled after both ticks"), Stored.bHandbrakeCancelled);
		TestFalse(TEXT("the stored command released the handbrake"), Stored.Command.bHandbrake);
		TestTrue(TEXT("the stored command thrusts on"), Stored.Command.Thrust > 0.f);

		// The real law on exactly the hand-off physics would fly: a drift caught mid-hold with a charge and speed
		// meets the release as cancelled, so its charge is dropped -- not counted as a boost -- and nothing drifts on.
		FFlightDriftState State;
		State.bDrifting = true;
		State.DriftTransitions = 1;
		State.bHandbrakeHeld = true;
		State.ChargeSeconds = 1.5f;
		FlightControlMath::LinearAccelWorld(State, FQuat::Identity, FVector(0.0, 30.0, 0.0) * FlightCoreMath::CmPerMeter,
			Stored.Command, Stored.bHandbrakeCancelled, Stored.ControlParams, 1.f / 120.f);
		TestEqual(TEXT("no boost counted"), State.BoostCount, 0);
		TestEqual(TEXT("the charge is gone"), State.ChargeSeconds, 0.f, 1e-6f);
		TestFalse(TEXT("the drift is off"), State.bDrifting);
	});

	It("a block that lands between two ticks cancels the release the second tick stores", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// The block arrives after a tick has read the held handbrake and the player releases before the next one:
		// no tick ever sees the raw held-then-dropped edge, so only the block itself can mark the release cancelled.
		FFlightRawInput Raw;
		Raw.bHandbrake = true;
		Raw.Throttle = 1.f;
		Input(Raw, 0.016f);
		TestFalse(TEXT("held and not yet blocked: not cancelled"), HandbrakeCancelled());

		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Handbrake));
		Raw.bHandbrake = false;
		Input(Raw, 0.016f);
		TestTrue(TEXT("the release under the fresh block is cancelled"), HandbrakeCancelled());

		Ship->UnblockInput(TEXT("Dialogue"));
		Input(Raw, 0.016f);
		TestFalse(TEXT("not cancelled once the block is gone"), HandbrakeCancelled());
	});

	It("the drift telemetry starts at zero", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const auto ExpectRestedTelemetry = [this](const TCHAR* What)
		{
			const FFlightTelemetry T = Ship->GetTelemetry();
			TestFalse(*FString::Printf(TEXT("handbrake off %s"), What), T.bHandbrake);
			TestFalse(*FString::Printf(TEXT("not drifting %s"), What), T.bDrifting);
			TestEqual(*FString::Printf(TEXT("no charge %s"), What), T.DriftCharge, 0.f);
			TestEqual(*FString::Printf(TEXT("no drift slide %s"), What), T.DriftSlide, 0.f);
			TestEqual(*FString::Printf(TEXT("no slip %s"), What), T.SlipDeg, 0.f);
			TestEqual(*FString::Printf(TEXT("no boost seconds %s"), What), T.BoostRemaining, 0.f);
			TestEqual(*FString::Printf(TEXT("no boost power %s"), What), T.BoostPower, 0.f);
			TestEqual(*FString::Printf(TEXT("no camera roll %s"), What), T.CameraRollDeg, 0.f);
		};
		ExpectRestedTelemetry(TEXT("before the first tick"));
		TickShip(0.5f);
		ExpectRestedTelemetry(TEXT("after a tick without input"));
	});

	It("the drift telemetry's charge is the reported charge seconds over three levels", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightControlParams Control;
		Ship->GetEffectiveControlParams(Control);
		const float SecondsPerLevel = Control.DriftSecondsPerLevel;
		const TArray<TPair<float, float>> Cases = { { 1.f, 1.f / 3.f }, { 2.f, 2.f / 3.f }, { 3.f, 1.f } };
		for (const TPair<float, float>& Case : Cases)
		{
			FFlightDriftState State;
			State.bDrifting = true;
			State.ChargeSeconds = Case.Key * SecondsPerLevel;
			InjectSnapshot(State, 0);
			TickShip(0.016f);
			TestEqual(*FString::Printf(TEXT("charge at %.0f levels"), Case.Key), Ship->GetTelemetry().DriftCharge, Case.Value, 1e-5f);
		}
	});

	It("the drift telemetry's slide is the reported slide, and a switch of sides sends no OnDriftChanged", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		FFlightDriftState State;
		State.bDrifting = true;
		State.Direction = 1;
		State.DriftTransitions = 1;
		State.Slide = 0.4f;
		InjectSnapshot(State, 0);
		TickShip(0.016f);
		TestEqual(TEXT("slide to the right"), Ship->GetTelemetry().DriftSlide, 0.4f, 1e-6f);
		TestEqual(TEXT("one drift event so far"), Listener->DriftCount, 1);

		State.Direction = -1;
		State.Slide = -0.3f;
		InjectSnapshot(State, 0);
		TickShip(0.016f);
		TestEqual(TEXT("slide to the left"), Ship->GetTelemetry().DriftSlide, -0.3f, 1e-6f);
		TestTrue(TEXT("still reported drifting"), Ship->GetTelemetry().bDrifting);
		TestEqual(TEXT("the switch sent no event"), Listener->DriftCount, 1);
	});

	It("ResetTo clears the drift telemetry's slide", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		FFlightDriftState State;
		State.bDrifting = true;
		State.Direction = 1;
		State.DriftTransitions = 1;
		State.Slide = 0.6f;
		InjectSnapshot(State, 0);
		TickShip(0.016f);
		TestEqual(TEXT("slide before the reset"), Ship->GetTelemetry().DriftSlide, 0.6f, 1e-6f);
		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("slide after the reset"), Ship->GetTelemetry().DriftSlide, 0.f);
		TickShip(0.016f);
		TestEqual(TEXT("slide after the next tick"), Ship->GetTelemetry().DriftSlide, 0.f);
	});

	It("the telemetry's handbrake follows a blocked handbrake", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.bHandbrake = true;
		Input(Raw, 0.1f);
		TestTrue(TEXT("held"), Ship->GetTelemetry().bHandbrake);

		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Handbrake));
		Input(Raw, 0.1f);
		TestFalse(TEXT("blocked"), Ship->GetTelemetry().bHandbrake);
	});

	It("the telemetry's slip is the velocity's angle against the nose, zero under 0.1 m/s", [this]()
	{
		if (!Ship)
		{
			return;
		}
		if (!GiveBodyPhysics())
		{
			return;
		}
		Ship->DispatchBeginPlay();
		// A 10 m/s velocity across the nose (heading +Y, velocity +X): a right angle.
		Ship->SetActorRotation(FRotator(0.0, 90.0, 0.0));
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(1000.0, 0.0, 0.0));
		TickShip(0.016f);
		TestEqual(TEXT("a crosswind's slip"), Ship->GetTelemetry().SlipDeg, 90.f, 0.5f);

		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(5.0, 0.0, 0.0));
		TickShip(0.016f);
		TestEqual(TEXT("a crawl reads no slip"), Ship->GetTelemetry().SlipDeg, 0.f);
	});

	It("TeleportTo and ResetTo zero the camera roll", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera) || !TickRightTurn())
		{
			return;
		}
		TestTrue(TEXT("rolled by the turn"), Ship->GetTelemetry().CameraRollDeg > 13.f);

		Ship->TeleportTo(FTransform::Identity);
		TestEqual(TEXT("the teleport zeroes the roll"), Ship->GetTelemetry().CameraRollDeg, 0.f);
		TestTrue(TEXT("the camera is level"), FMath::IsNearlyZero(Camera->GetRelativeRotation().Roll));

		if (!TickRightTurn())
		{
			return;
		}
		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("the reset zeroes the roll"), Ship->GetTelemetry().CameraRollDeg, 0.f);
		TestTrue(TEXT("the camera is level again"), FMath::IsNearlyZero(Camera->GetRelativeRotation().Roll));
	});

	It("a right turn rolls the camera with its right side down", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera) || !TickRightTurn())
		{
			return;
		}
		// Three seconds at the tuning's TurnRate yaw: settled at CameraRollMax, past the deadzone. The sign is the
		// camera's right side low in world space (the model banks the same way), not an assumption.
		TestTrue(TEXT("rolled past 13 deg"), Ship->GetTelemetry().CameraRollDeg > 13.f);
		TestTrue(TEXT("the camera's right side down"), Camera->GetRightVector().Z < 0.f);
	});

	It("banks the picture the way the ship banks, wherever the free look turns the view", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>();
		if (!TestNotNull(TEXT("camera"), Camera) || !TestNotNull(TEXT("arm"), Arm) || !GiveBodyPhysics())
		{
			return;
		}
		Ship->DispatchBeginPlay();
		// The stick turns the view YawDeg further right and the arm settles on it; then the mouse button holds the view
		// through a 3 s right turn at the tuning's yaw rate, settled at CameraRollMax. Returns the camera's right, world.
		const auto TurnThenRoll = [this, Camera, Arm](double YawDeg)
		{
			FFlightRawInput Look;
			Look.LookStick = FVector2D(1.0, 0.0);
			const float LookSeconds = static_cast<float>(YawDeg / Ship->GetControlParams().FreeLookStickRate);
			FlightShipTest::Input(Ship, Look, LookSeconds);
			// The arm's rotation lag trails a moving target (one long tick ramps it): a few long ticks settle it.
			for (int32 Tick = 0; Tick < 4; ++Tick)
			{
				Arm->TickComponent(3.f, LEVELTICK_All, nullptr);
			}
			FFlightRawInput Hold;
			Hold.bFreeLook = true;
			Ship->GetBody()->SetPhysicsAngularVelocityInDegrees(FVector(0.0, 0.0, Ship->GetControlParams().TurnRate));
			FlightShipTest::Input(Ship, Hold, 3.f);
			return Camera->GetRightVector();
		};
		// The ship's right wing goes down. On the picture that is the right side looking forward (the spec above), no
		// side looking straight across, and the left side looking back, where the ship's right is the picture's left.
		const FVector Across = TurnThenRoll(90.0);
		TestTrue(*FString::Printf(TEXT("looking across, the picture stays level: right %s"), *Across.ToString()), FMath::Abs(Across.Z) < 1e-3);
		// 90 more stops at the yaw limit, 170 by default.
		const FVector Back = TurnThenRoll(90.0);
		const double BackBankDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Back.Z, -1.0, 1.0)));
		TestTrue(*FString::Printf(TEXT("looking back, the picture's right side goes up by about the whole roll: %.2f deg"), BackBankDeg),
			BackBankDeg > 12.5);
	});

	It("GetDriftArcRateDegS returns the snapshot's arc while the snapshot's generation matches", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestEqual(TEXT("no arc before any step"), Ship->GetDriftArcRateDegS(), 0.0);
		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		InjectSnapshot(State, RequestGeneration(), 42.f);
		TestEqual(TEXT("the step's published arc"), Ship->GetDriftArcRateDegS(), 42.0);
	});

	It("ResetTo hides the old generation's arc until a snapshot of the new generation is written", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		const uint32 OldGeneration = RequestGeneration();
		InjectSnapshot(State, OldGeneration, 42.f);
		TestEqual(TEXT("arc before the reset"), Ship->GetDriftArcRateDegS(), 42.0);

		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("zero right after the reset"), Ship->GetDriftArcRateDegS(), 0.0);

		// A snapshot of the old generation, written after the reset, is still ignored.
		InjectSnapshot(State, OldGeneration, 42.f);
		TestEqual(TEXT("the stale generation is ignored"), Ship->GetDriftArcRateDegS(), 0.0);

		// Once physics steps the new generation, its arc is read again.
		const uint32 NewGeneration = RequestGeneration();
		TestTrue(TEXT("the reset bumped the generation"), NewGeneration != OldGeneration);
		InjectSnapshot(State, NewGeneration, 35.f);
		TestEqual(TEXT("the new generation's arc"), Ship->GetDriftArcRateDegS(), 35.0);
	});

	It("GetDriftSide returns the snapshot's healthy drift side while the snapshot's generation matches", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestEqual(TEXT("no side before any step"), Ship->GetDriftSide(), 0);
		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		InjectSnapshot(State, RequestGeneration(), 42.f);
		TestEqual(TEXT("the step's published right side"), Ship->GetDriftSide(), 1);
		State.Direction = -1;
		State.Slide = -1.f;
		InjectSnapshot(State, RequestGeneration(), -42.f);
		TestEqual(TEXT("the step's published left side"), Ship->GetDriftSide(), -1);
		State.GripLossRemaining = 0.2f;
		InjectSnapshot(State, RequestGeneration());
		TestEqual(TEXT("grip loss hides the side"), Ship->GetDriftSide(), 0);
		State.GripLossRemaining = 0.f;
		State.bSlideBroken = true;
		InjectSnapshot(State, RequestGeneration());
		TestEqual(TEXT("a broken slide hides the side"), Ship->GetDriftSide(), 0);
	});

	It("ResetTo hides the old generation's drift side until a snapshot of the new generation is written", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightDriftState State;
		State.Direction = -1;
		State.Slide = -1.f;
		const uint32 OldGeneration = RequestGeneration();
		InjectSnapshot(State, OldGeneration, -42.f);
		TestEqual(TEXT("side before the reset"), Ship->GetDriftSide(), -1);

		Ship->ResetTo(FTransform::Identity);
		TestEqual(TEXT("zero right after the reset"), Ship->GetDriftSide(), 0);

		// A snapshot of the old generation, written after the reset, is still ignored.
		InjectSnapshot(State, OldGeneration, -42.f);
		TestEqual(TEXT("the stale generation is ignored"), Ship->GetDriftSide(), 0);

		// Once physics steps the new generation, its side is read again.
		const uint32 NewGeneration = RequestGeneration();
		TestTrue(TEXT("the reset bumped the generation"), NewGeneration != OldGeneration);
		InjectSnapshot(State, NewGeneration, -35.f);
		TestEqual(TEXT("the new generation's side"), Ship->GetDriftSide(), -1);
	});

	It("a new stick ticked without a physics step keeps the previous step's arc", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		InjectSnapshot(State, RequestGeneration(), 42.f);
		FFlightRawInput Raw;
		Raw.Turn = -1.f;
		Raw.Throttle = 1.f;
		Raw.bHandbrake = true;
		Input(Raw, 0.1f);
		TestEqual(TEXT("the tick did not overwrite the step's arc"), Ship->GetDriftArcRateDegS(), 42.0);
		TestEqual(TEXT("the tick did not overwrite the step's side"), Ship->GetDriftSide(), 1);
	});

	It("the chase arm hands the pawn's drift arc rate to the chase camera", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		UFlightControlTuning* Tuning = NewObject<UFlightControlTuning>();
		Tuning->Control.bChaseCamera = true;
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("tuning property"), TuningProperty))
		{
			return;
		}
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, Tuning);

		// Ticks the ship, then its arm, as the camera spec drives them.
		const auto TickShipAndArm = [this, Arm](float Dt)
		{
			TickShip(Dt);
			Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		};
		TickShipAndArm(1.f / 60.f);
		TestTrue(TEXT("chasing"), Arm->IsChasing());
		TestEqual(TEXT("no drift: the camera gets zero"), Arm->GetChaseCamera().DriftArcRateDegS, 0.0);
		TestEqual(TEXT("no drift: the camera gets no side"), Arm->GetChaseCamera().DriftSide, 0);

		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		// The pawn ticks before the snapshot is written: its Tick could not have seen this arc, so only the arm's
		// post-physics update reading the pawn's query now can put it on the camera.
		TickShip(1.f / 60.f);
		InjectSnapshot(State, RequestGeneration(), 42.f);
		Arm->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
		TestEqual(TEXT("the camera gets the pawn's arc"), Arm->GetChaseCamera().DriftArcRateDegS, 42.0);
		TestEqual(TEXT("it equals the pawn's query"), Arm->GetChaseCamera().DriftArcRateDegS, Ship->GetDriftArcRateDegS());
		TestEqual(TEXT("the camera gets the pawn's side"), Arm->GetChaseCamera().DriftSide, 1);
		TestEqual(TEXT("it equals the pawn's side query"), Arm->GetChaseCamera().DriftSide, Ship->GetDriftSide());

		Ship->ResetTo(FTransform::Identity);
		TickShipAndArm(1.f / 60.f);
		TestEqual(TEXT("after the reset the camera gets zero"), Arm->GetChaseCamera().DriftArcRateDegS, 0.0);
		TestEqual(TEXT("after the reset the camera gets no side"), Arm->GetChaseCamera().DriftSide, 0);
	});

	It("the chase arm puts the pawn's drift values on the chase camera before its update", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		UFlightControlTuning* Tuning = NewObject<UFlightControlTuning>();
		Tuning->Control.bChaseCamera = true;
		Tuning->Control.CameraDriftSlideLagSec = 0.03f;
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("tuning property"), TuningProperty) || !GiveBodyPhysics())
		{
			return;
		}
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, Tuning);

		// The first arm tick snaps the chase camera; the ship at rest shows no slide.
		const float Dt = 1.f / 60.f;
		TickShip(Dt);
		Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		TestTrue(TEXT("chasing"), Arm->IsChasing());
		TestEqual(TEXT("no drift: no slide"), Arm->GetChaseCamera().DriftSlideOffsetCm, 0.0);

		// The body moves 20 m/s to the left of the nose (+X): the slide's target is -(-2000 cm/s) x 0.03 s = +60 cm to
		// the right, the right drift's side, eased by 1 - e^(-CameraLagSpeed x Dt) on the first step.
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(0.0, -2000.0, 0.0));
		FFlightDriftState State;
		State.Direction = 1;
		State.Slide = 1.f;
		// Written after the pawn's tick: the pawn's Tick could not have seen it, so only the arm's own post-physics
		// update reading the pawn's query now can put the side into this Chase.Update.
		TickShip(Dt);
		InjectSnapshot(State, RequestGeneration(), 42.f);
		Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		const FFlightChaseCamera& Chase = Arm->GetChaseCamera();
		const double SlideTargetCm = 2000.0 * static_cast<double>(Tuning->Control.CameraDriftSlideLagSec);
		const double SlideFirstCm = SlideTargetCm * (1.0 - FMath::Exp(-static_cast<double>(Tuning->Control.CameraLagSpeed) * static_cast<double>(Dt)));
		AddInfo(FString::Printf(TEXT("first tick after injection: side %d, slide %.4f cm (expected %.4f cm)"),
			Chase.DriftSide, Chase.DriftSlideOffsetCm, SlideFirstCm));
		TestEqual(TEXT("the camera gets the pawn's side"), Chase.DriftSide, 1);
		TestEqual(TEXT("the first tick eases the slide toward +60 cm"), Chase.DriftSlideOffsetCm, SlideFirstCm, 1e-3);

		// After a reset the generation is stale and the camera drops the side and the slide.
		Ship->ResetTo(FTransform::Identity);
		TickShip(Dt);
		Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		TestEqual(TEXT("after the reset the camera gets no side"), Chase.DriftSide, 0);
		TestEqual(TEXT("after the reset the slide snaps to 0"), Chase.DriftSlideOffsetCm, 0.0);
	});

	It("the chase arm bounds the look-ahead with the drift arc injected before its update", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		UFlightControlTuning* DriftTuning = NewObject<UFlightControlTuning>();
		DriftTuning->Control.bChaseCamera = true;
		DriftTuning->Control.bCameraLookAheadSlowerHeading = true;
		DriftTuning->Control.CameraLookAheadBuildRate = 0.f;
		DriftTuning->Control.CameraLookAheadSec = 0.10f;
		DriftTuning->Control.CameraLookMaxOffsetDeg = 12.f;
		DriftTuning->Control.CameraLookLagSpeed = 10.f;
		FObjectProperty* DriftTuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		if (!TestNotNull(TEXT("tuning property"), DriftTuningProperty) || !GiveBodyPhysics())
		{
			return;
		}
		DriftTuningProperty->SetObjectPropertyValue_InContainer(Ship, DriftTuning);

		// The first arm tick snaps the chase camera at 60 m/s along the nose (+X), seeding both heading histories.
		const float ChaseDt = 1.f / 60.f;
		const double DriftSpeedCmS = 6000.0;
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(DriftSpeedCmS, 0.0, 0.0));
		TickShip(ChaseDt);
		Arm->TickComponent(ChaseDt, LEVELTICK_All, nullptr);
		TestTrue(TEXT("chasing"), Arm->IsChasing());
		TestTrue(TEXT("the snap leaves no lead"), Arm->GetChaseCamera().LeadRate.IsNearlyZero());

		// One 60 Hz step turns the nose and the velocity 1.5 deg right together, 90 deg/s for both headings.
		const FRotator ChaseTurn(0.0, 1.5, 0.0);
		Ship->SetActorRotation(ChaseTurn);
		Ship->GetBody()->SetPhysicsLinearVelocity(ChaseTurn.Vector() * DriftSpeedCmS);
		TickShip(ChaseDt);
		FFlightDriftState DriftState;
		DriftState.Direction = 1;
		DriftState.Slide = 1.f;
		// Written after the pawn's tick: only the arm's post-physics update reading the pawn's query now can put the arc
		// into this Chase.Update. The 90 deg/s turn alone would build a 90 deg/s lead; the 42 deg/s arc injected for
		// this tick bounds it to 42, so an arc assigned after the update leaves the lead near 90.
		InjectSnapshot(DriftState, RequestGeneration(), 42.f);
		Arm->TickComponent(ChaseDt, LEVELTICK_All, nullptr);
		const FFlightChaseCamera& ChaseCamera = Arm->GetChaseCamera();
		const double DriftLeadDegS = FMath::RadiansToDegrees(ChaseCamera.LeadRate.Z);
		AddInfo(FString::Printf(TEXT("turn tick: arc %.1f deg/s, lead rate %.4f deg/s about world up, velocity %s cm/s"),
			ChaseCamera.DriftArcRateDegS, DriftLeadDegS, *ChaseCamera.ShipVelocityCmS.ToString()));
		TestTrue(TEXT("the arm read the turned 60 m/s velocity"),
			ChaseCamera.ShipVelocityCmS.Equals(ChaseTurn.Vector() * DriftSpeedCmS, 1e-3));
		TestEqual(TEXT("the camera gets the arc injected before its update"), ChaseCamera.DriftArcRateDegS, 42.0);
		TestEqual(TEXT("the lead rate along world up is bounded by the injected 42 deg/s arc"), DriftLeadDegS, 42.0, 0.05);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
