#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FlightShipEvents.h"
#include "FlightShipTestListener.h"
#include "FlightShipTestLogCapture.h"
#include "FlightShipTestWorld.h"
#include "GameFramework/SpringArmComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipApiSpec, "FlightControl.Ship.FlightShipApi",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;
	UFlightShipTestListener* Listener = nullptr;

	void Input(const FFlightRawInput& Raw, float Seconds)
	{
		FlightShipTest::Input(Ship, Raw, Seconds);
	}

	/**
	 * The bare test ship has no mesh and so no physics body. The engine's cube gives it one, for the tests that set and
	 * read a velocity (the hit law measures impacts from it).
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

END_DEFINE_SPEC(FFlightShipApiSpec)

void FFlightShipApiSpec::Define()
{
	BeforeEach([this]()
	{
		// The same bare world as the pawn spec, with its actors initialized for play: AActor::ProcessEvent only runs a
		// delegate's UFUNCTION (OnMeshHit) after that, and without it the hit broadcast silently does nothing. The
		// listener is the object the ship's delegates call.
		World = FlightShipTest::CreateWorld();
		FlightShipTest::InitializeActorsForPlay(World);
		Ship = FlightShipTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Listener = NewObject<UFlightShipTestListener>(Ship);
		Ship->OnContact.AddDynamic(Listener, &UFlightShipTestListener::OnContact);
		Ship->OnReset.AddDynamic(Listener, &UFlightShipTestListener::OnReset);
		Ship->OnAfterburnerChanged.AddDynamic(Listener, &UFlightShipTestListener::OnAfterburnerChanged);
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

	It("ReportContact broadcasts the event as given", [this]()
	{
		if (!Ship || !Listener) return;
		FFlightContactEvent Contact;
		Contact.ImpactSpeedMs = 12.f;
		Contact.ImpactPoint = FVector(1, 2, 3);
		Contact.ImpactNormal = FVector::UpVector;
		Contact.NormalImpulse = FVector(4, 5, 6);
		Contact.bNewImpact = false;
		Contact.OtherActor = Ship;
		Contact.OtherComponent = Ship->GetBody();
		Ship->ReportContact(Contact);
		TestEqual(TEXT("one contact"), Listener->ContactCount, 1);
		TestEqual(TEXT("speed"), Listener->LastContact.ImpactSpeedMs, 12.f);
		TestTrue(TEXT("point"), Listener->LastContact.ImpactPoint.Equals(FVector(1, 2, 3)));
		TestTrue(TEXT("normal"), Listener->LastContact.ImpactNormal.Equals(FVector::UpVector));
		TestTrue(TEXT("impulse"), Listener->LastContact.NormalImpulse.Equals(FVector(4, 5, 6)));
		TestFalse(TEXT("continuing"), Listener->LastContact.bNewImpact);
		TestTrue(TEXT("actor"), Listener->LastContact.OtherActor == Ship);
		TestTrue(TEXT("component"), Listener->LastContact.OtherComponent == Ship->GetBody());
	});

	It("ReportContact records a recordable impact", [this]()
	{
		if (!Ship) return;
		FFlightContactEvent Contact;
		Contact.ImpactSpeedMs = 12.f;
		Ship->ReportContact(Contact);
		TestTrue(TEXT("impact recorded"), Ship->GetTelemetry().bHasImpact);
		TestEqual(TEXT("impact speed"), Ship->GetTelemetry().LastImpactMs, 12.f);
	});

	It("puts the ship at rest with thrust, afterburner, view and model cleared, and says so", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = true;
		Raw.LookStick = FVector2D(1.0, 0.0);
		Raw.Turn = 1.f;
		Input(Raw, 0.5f);
		const FTransform Where(FRotator(0.0, 45.0, 0.0), FVector(100.0, 200.0, 300.0));
		Ship->ResetTo(Where);
		TestTrue(TEXT("visual root level at once"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-6));
		TestEqual(TEXT("reset event"), Listener->ResetCount, 1);
		Input(FFlightRawInput(), 0.001f);
		TestTrue(TEXT("moved"), Ship->GetActorLocation().Equals(Where.GetLocation(), 1e-3));
		TestEqual(TEXT("thrust off"), Ship->GetTelemetry().Throttle, 0.f);
		TestFalse(TEXT("afterburner off"), Ship->GetTelemetry().bAfterburner);
		TestTrue(TEXT("view centred"), Ship->GetTelemetry().FreeLookOffset.IsNearlyZero(1e-3));
		TestTrue(TEXT("model level"), FMath::Abs(Ship->GetTelemetry().VisualRollDeg) < 1.f);
	});

	It("clears the contact, impact, landing and afterburner state on ResetTo", [this]()
	{
		if (!Ship || !Listener || !GiveBodyPhysics())
		{
			return;
		}
		// OnMeshHit is bound in BeginPlay; the bare world has not begun play, so dispatch it by hand.
		Ship->DispatchBeginPlay();
		// A 10 m/s approach recorded by the tick, then the hit itself: a recordable impact.
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(0.0, 0.0, -1000.0));
		Input(FFlightRawInput(), 0.001f);
		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		TestEqual(TEXT("hit reported"), Listener->ContactCount, 1);
		TestTrue(TEXT("a Chaos hit is new"), Listener->LastContact.bNewImpact);
		TestTrue(TEXT("impact recorded"), Ship->GetTelemetry().bHasImpact);
		TestEqual(TEXT("impact speed"), Ship->GetTelemetry().LastImpactMs, 10.f, 0.01f);

		// Resting on the floor for longer than LandedHoldTime: landed.
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Input(FFlightRawInput(), 0.6f);
		TestTrue(TEXT("landed before the reset"), Ship->GetTelemetry().bLanded);

		// With the afterburner lit, the reset must say it went out before OnReset.
		FFlightRawInput Lit;
		Lit.Throttle = 1.f;
		Lit.bAfterburner = true;
		Input(Lit, 0.1f);
		TestTrue(TEXT("afterburner lit before the reset"), Ship->GetTelemetry().bAfterburner);

		Listener->EventOrder.Reset();
		Ship->ResetTo(FTransform::Identity);
		TestFalse(TEXT("impact cleared"), Ship->GetTelemetry().bHasImpact);
		TestEqual(TEXT("impact speed cleared"), Ship->GetTelemetry().LastImpactMs, 0.f);
		// The broadcast handlers see a settled ship, not the telemetry the last tick measured.
		TestEqual(TEXT("thrust telemetry cleared"), Ship->GetTelemetry().Throttle, 0.f);
		TestFalse(TEXT("afterburner telemetry cleared"), Ship->GetTelemetry().bAfterburner);
		TestFalse(TEXT("landed telemetry cleared"), Ship->GetTelemetry().bLanded);
		TestEqual(TEXT("reset events"), Listener->EventOrder.Num(), 2);
		if (Listener->EventOrder.Num() == 2)
		{
			TestEqual(TEXT("afterburner first"), Listener->EventOrder[0], FString(TEXT("afterburner out")));
			TestEqual(TEXT("reset second"), Listener->EventOrder[1], FString(TEXT("reset")));
		}
		Input(FFlightRawInput(), 0.001f);
		TestEqual(TEXT("no second afterburner change"), Listener->AfterburnerCount, 2);
		TestFalse(TEXT("not landed after the reset"), Ship->GetTelemetry().bLanded);
	});

	It("forgets the last hit on ResetTo, so resting afterwards does not land again", [this]()
	{
		if (!Ship || !Listener || !GiveBodyPhysics())
		{
			return;
		}
		Ship->DispatchBeginPlay();
		// A hit this fresh would keep IsInContact true for the contact window if LastHitTime survived the reset.
		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		Ship->ResetTo(Ship->GetActorTransform());
		// Longer than LandedHoldTime at rest: still in contact would land the ship again.
		Input(FFlightRawInput(), FFlightBodyParams().LandedHoldTime + 0.1f);
		TestFalse(TEXT("not landed after the reset"), Ship->GetTelemetry().bLanded);
	});

	It("silences only the blocked inputs", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->BlockInput(TEXT("Aim"), static_cast<int32>(EFlightInputMask::Throttle | EFlightInputMask::Afterburner));
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bThrustButton = true;
		Raw.bAfterburner = true;
		Raw.Turn = 1.f;
		Input(Raw, 0.5f);
		TestEqual(TEXT("no thrust"), Ship->GetTelemetry().Throttle, 0.f);
		TestFalse(TEXT("no afterburner"), Ship->GetTelemetry().bAfterburner);
		TestTrue(TEXT("turn still tilts the model"), Ship->GetTelemetry().VisualRollDeg > 10.f);
	});

	It("levels with the pitch blocked but holds the pitch with auto-level blocked", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Pitch));
		FFlightRawInput Held;
		Held.Pitch = 1.f;
		Input(Held, 0.5f);
		TestTrue(TEXT("the blocked pitch still levels off"), Ship->GetTelemetry().bAutoLevel);

		Ship->UnblockInput(TEXT("Dialogue"));
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::AutoLevel));
		FFlightRawInput Button;
		Button.bAutoLevel = true;
		Input(Button, 0.5f);
		TestFalse(TEXT("the blocked auto-level holds the centred pitch"), Ship->GetTelemetry().bAutoLevel);
	});

	It("keeps the thrust button's thrust when only the afterburner is blocked", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Afterburner));
		FFlightRawInput Raw;
		Raw.bThrustButton = true;
		Raw.bAfterburner = true;
		Input(Raw, 0.5f);
		TestEqual(TEXT("button thrust"), Ship->GetTelemetry().Throttle, 1.f);
		TestFalse(TEXT("no afterburner"), Ship->GetTelemetry().bAfterburner);
	});

	It("keeps each reason's block until that reason lifts it", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->BlockInput(TEXT("Aim"), static_cast<int32>(EFlightInputMask::Throttle));
		Ship->BlockInput(TEXT("Mining"), static_cast<int32>(EFlightInputMask::Throttle | EFlightInputMask::Afterburner));
		Ship->UnblockInput(TEXT("Aim"));
		TestEqual(TEXT("mining still blocks"), Ship->GetBlockedInput(), static_cast<int32>(EFlightInputMask::Throttle | EFlightInputMask::Afterburner));
		Ship->BlockInput(TEXT("Mining"), static_cast<int32>(EFlightInputMask::Pitch));
		TestEqual(TEXT("same reason replaces"), Ship->GetBlockedInput(), static_cast<int32>(EFlightInputMask::Pitch));
		Ship->UnblockInput(TEXT("Mining"));
		TestEqual(TEXT("all lifted"), Ship->GetBlockedInput(), 0);
	});

	It("logs an unblock of a reason that is not blocked once per reason, naming the reason", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// An unblock of a reason nobody blocked changes nothing and says so the first time, so a typo in the reason shows
		// up while an unblock that runs every frame does not flood the log. The log remembers reasons for the whole
		// process, so these two are unique to this run.
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		const FName OtherTypo = FlightShipTest::UniqueReason(TEXT("OtherTypo"));
		const FString TypoLine = FString::Printf(TEXT("UnblockInput: no input block for reason '%s'"), *Typo.ToString());
		const FString OtherTypoLine = FString::Printf(TEXT("UnblockInput: no input block for reason '%s'"), *OtherTypo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->UnblockInput(Typo);
		TestEqual(TEXT("the first unblock logs the line"), Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->UnblockInput(Typo);
		Ship->UnblockInput(Typo);
		TestEqual(TEXT("a second and third unblock of the same reason log nothing more"),
			Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->UnblockInput(OtherTypo);
		TestEqual(TEXT("another reason logs its own line"), Capture.LinesContaining(ELogVerbosity::Log, OtherTypoLine).Num(), 1);
		TestEqual(TEXT("two lines in all"), Capture.LinesContaining(ELogVerbosity::Log, TEXT("UnblockInput:")).Num(), 2);
		TestEqual(TEXT("nothing blocked"), Ship->GetBlockedInput(), 0);
	});

	It("says nothing when an unblock lifts an active block", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->BlockInput(TEXT("Dialogue"), static_cast<int32>(EFlightInputMask::Throttle));
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));
		Ship->UnblockInput(TEXT("Dialogue"));
		// The unknown unblock after it is the positive control: the capture works, and the active unblock wrote no
		// UnblockInput line at all — not merely none naming its reason. A success log in another wording would fail. Its
		// reason is unique to this run, because the log says each unknown reason once per process.
		Ship->UnblockInput(Typo);
		const TArray<FlightShipTest::FLogCapture::FLine> Unblocks =
			Capture.LinesContaining(ELogVerbosity::Log, TEXT("UnblockInput:"));
		TestEqual(TEXT("only the unknown reason wrote an UnblockInput line"), Unblocks.Num(), 1);
		TestTrue(TEXT("the one line is the unknown reason's"),
			Unblocks.Num() == 1 && Unblocks[0].Text.Contains(FString::Printf(TEXT("reason '%s'"), *Typo.ToString())));
		TestEqual(TEXT("block lifted"), Ship->GetBlockedInput(), 0);
	});

	It("silences the free look's button, mouse and stick together", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		Ship->BlockInput(TEXT("Aim"), static_cast<int32>(EFlightInputMask::FreeLook));
		FFlightRawInput Raw;
		Raw.bFreeLook = true;
		Raw.Look = FVector2D(5.0, 0.0);
		Raw.LookStick = FVector2D(1.0, 0.0);
		Input(Raw, 0.5f);
		TestFalse(TEXT("no free look"), Ship->GetTelemetry().bFreeLook);
		TestTrue(TEXT("view centred"), Ship->GetTelemetry().FreeLookOffset.IsNearlyZero(1e-6));
	});

	It("gives the handbrake its own mask bit, which a reason blocks alone", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestEqual(TEXT("the handbrake mask bit"), static_cast<int32>(EFlightInputMask::Handbrake), 1 << 6);
		Ship->BlockInput(TEXT("Drift"), static_cast<int32>(EFlightInputMask::Handbrake));
		TestEqual(TEXT("the handbrake shows alone"),
			Ship->GetBlockedInput(), static_cast<int32>(EFlightInputMask::Handbrake));
	});

	It("tells when the afterburner lights and goes out", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		FFlightRawInput Lit;
		Lit.Throttle = 1.f;
		Lit.bAfterburner = true;
		Input(Lit, 0.1f);
		FFlightRawInput Thrusting;
		Thrusting.Throttle = 1.f;
		Input(Thrusting, 0.1f);
		TestEqual(TEXT("two changes"), Listener->AfterburnerCount, 2);
		if (Listener->AfterburnerStates.Num() == 2)
		{
			TestTrue(TEXT("lit first"), Listener->AfterburnerStates[0]);
			TestFalse(TEXT("out second"), Listener->AfterburnerStates[1]);
		}
	});

	It("moves the ship without touching its state on TeleportTo", [this]()
	{
		if (!Ship || !Listener)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.Turn = 1.f;
		Input(Raw, 0.5f);
		const float RollBefore = Ship->GetTelemetry().VisualRollDeg;
		const FQuat TiltBefore = Ship->GetVisualRoot()->GetRelativeRotation().Quaternion();
		TestTrue(TEXT("tilted before the move"), RollBefore > 10.f);
		TestFalse(TEXT("visual root tilted before the move"), TiltBefore.Equals(FQuat::Identity, 1e-3));
		const FTransform Where(FRotator(0.0, 10.0, 0.0), FVector(400.0, 500.0, 600.0));
		Ship->TeleportTo(Where);
		TestTrue(TEXT("moved"), Ship->GetActorLocation().Equals(Where.GetLocation(), 1e-3));
		// The visual root is what ResetTo resets at once, so a teleport that touched the model would show here before
		// the next tick could re-derive it from the tilt state.
		TestTrue(TEXT("model tilt kept"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(TiltBefore, 1e-6));
		// One small tick with the stick still held: the roll must carry on from where it was, not restart from level.
		Input(Raw, 0.001f);
		TestEqual(TEXT("model roll kept"), Ship->GetTelemetry().VisualRollDeg, RollBefore, 0.5f);
		TestEqual(TEXT("no reset event"), Listener->ResetCount, 0);
	});

	It("does not report a fake impact after TeleportTo", [this]()
	{
		if (!Ship || !Listener || !GiveBodyPhysics())
		{
			return;
		}
		Ship->DispatchBeginPlay();
		// The last tick saw a 10 m/s approach; a hit after the warp must not reuse it.
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(0.0, 0.0, -1000.0));
		Input(FFlightRawInput(), 0.001f);
		TestTrue(TEXT("velocity before the move"), Ship->GetBody()->GetPhysicsLinearVelocity().Equals(FVector(0.0, 0.0, -1000.0), 1.0));
		// The teleport keeps the velocity it finds; here it finds a ship that stopped.
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector::ZeroVector);
		TestTrue(TEXT("stopped before the move"), Ship->GetBody()->GetPhysicsLinearVelocity().IsNearlyZero(1.0));
		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.0, 0.0, 0.0)));
		FHitResult Hit;
		Hit.ImpactNormal = FVector::UpVector;
		Hit.ImpactPoint = Ship->GetActorLocation() - FVector(0.0, 0.0, 100.0);
		Ship->GetBody()->OnComponentHit.Broadcast(Ship->GetBody(), nullptr, nullptr, FVector::ZeroVector, Hit);
		TestEqual(TEXT("hit reported"), Listener->ContactCount, 1);
		TestEqual(TEXT("impact speed from the velocity after the move"), Listener->LastContact.ImpactSpeedMs, 0.f);
	});

	It("snaps the camera for the frame after ResetTo and TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>();
		if (!TestNotNull(TEXT("spring arm"), Arm))
		{
			return;
		}
		// In flight the arm lags; the construction-time state is off until the first tick.
		Input(FFlightRawInput(), 0.001f);
		TestTrue(TEXT("location lag in flight"), Arm->bEnableCameraLag);
		TestTrue(TEXT("rotation lag in flight"), Arm->bEnableCameraRotationLag);
		// The frame after a reset both lags are off, so the arm's tick snaps it to the new pose.
		Ship->ResetTo(FTransform(FRotator(0.0, 45.0, 0.0), FVector(100.0, 200.0, 300.0)));
		Input(FFlightRawInput(), 0.001f);
		TestFalse(TEXT("location lag off after ResetTo"), Arm->bEnableCameraLag);
		TestFalse(TEXT("rotation lag off after ResetTo"), Arm->bEnableCameraRotationLag);
		Input(FFlightRawInput(), 0.001f);
		TestTrue(TEXT("location lag back after ResetTo"), Arm->bEnableCameraLag);
		TestTrue(TEXT("rotation lag back after ResetTo"), Arm->bEnableCameraRotationLag);
		// A teleport snaps the same way and leaves the lag on again the frame after.
		Ship->TeleportTo(FTransform(FRotator(0.0, 10.0, 0.0), FVector(400.0, 500.0, 600.0)));
		Input(FFlightRawInput(), 0.001f);
		TestFalse(TEXT("location lag off after TeleportTo"), Arm->bEnableCameraLag);
		TestFalse(TEXT("rotation lag off after TeleportTo"), Arm->bEnableCameraRotationLag);
		Input(FFlightRawInput(), 0.001f);
		TestTrue(TEXT("location lag back after TeleportTo"), Arm->bEnableCameraLag);
		TestTrue(TEXT("rotation lag back after TeleportTo"), Arm->bEnableCameraRotationLag);
	});

	It("puts the nose's world heading in the telemetry", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetActorRotation(FRotator(0.0, 90.0, 0.0));
		Input(FFlightRawInput(), 0.001f);
		TestEqual(TEXT("heading"), Ship->GetTelemetry().HeadingDeg, 90.f, 1e-3f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
