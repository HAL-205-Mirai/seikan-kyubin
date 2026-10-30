#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "FlightShipEvents.h"
#include "FlightShipTestListener.h"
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

END_DEFINE_SPEC(FFlightShipApiSpec)

void FFlightShipApiSpec::Define()
{
	BeforeEach([this]()
	{
		// The same bare world as the pawn spec: no game mode, no controller, and a ship without a mesh (so no physics
		// body). The listener is the object the ship's delegates call.
		World = FlightShipTest::CreateWorld();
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
}

#endif // WITH_DEV_AUTOMATION_TESTS
