#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Flight/Ship/ShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShipPawnSpec, "FCS.Flight.Ship.ShipPawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AShipPawn* Ship = nullptr;

	/** AShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	void TickShip(float Dt)
	{
		static_cast<AActor*>(Ship)->Tick(Dt);
	}

	void ThrottleUp(float Seconds)
	{
		FJetRawInput Raw;
		Raw.Throttle = 1.f;
		Ship->SetJetDebugInputOverride(true, Raw);
		TickShip(Seconds);
		Ship->SetJetDebugInputOverride(true, FJetRawInput());
	}

	void DriveThrottleUp(float Seconds, bool bAfterburner = false)
	{
		FDriveRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = bAfterburner;
		Ship->SetDriveDebugInputOverride(true, Raw);
		TickShip(Seconds);
		Ship->SetDriveDebugInputOverride(true, FDriveRawInput());
	}

END_DEFINE_SPEC(FShipPawnSpec)

void FShipPawnSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world: no game mode, no controller, and a ship without a mesh (so no physics body).
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Ship = World ? World->SpawnActor<AShipPawn>() : nullptr;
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

	It("respawns where it was spawned, at rest, keeping the mode and zeroing the Jet throttle", [this]()
	{
		const FVector SpawnLocation(100.0, 200.0, 300.0);
		const FRotator SpawnRotation(0.0, 30.0, 0.0);
		Ship = World ? World->SpawnActor<AShipPawn>(SpawnLocation, SpawnRotation) : nullptr;
		if (!TestNotNull(TEXT("placed ship"), Ship))
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Jet);
		ThrottleUp(1.f);
		TestTrue(TEXT("throttle up"), Ship->GetTelemetry().Throttle > 0.1f);
		Ship->SetActorLocationAndRotation(FVector(5000.0, -300.0, 2000.0), FRotator(10.0, 80.0, -20.0));
		Ship->RespawnNow();
		TickShip(0.01f);
		TestTrue(TEXT("back at the spawn point"), Ship->GetActorLocation().Equals(SpawnLocation, 0.01));
		TestTrue(TEXT("facing as spawned"), Ship->GetActorQuat().Equals(SpawnRotation.Quaternion(), 1e-4));
		TestTrue(TEXT("still Jet"), Ship->GetControlMode() == EShipControlMode::Jet);
		TestEqual(TEXT("throttle zeroed"), Ship->GetTelemetry().Throttle, 0.f, 1e-4f);
		TestEqual(TEXT("no hold in progress"), Ship->GetRespawnProgress(), 0.f);
	});

	It("starts in the Drive mode by default", [this]()
	{
		if (Ship)
		{
			TestTrue(TEXT("mode"), Ship->GetControlMode() == EShipControlMode::Drive);
		}
	});

	It("spawns BP_Ship in the Drive mode", [this]()
	{
		const UClass* ShipClass = LoadClass<AShipPawn>(nullptr, TEXT("/Game/Flight/BP_Ship.BP_Ship_C"));
		const FProperty* Property = ShipClass ? ShipClass->FindPropertyByName(TEXT("DefaultControlMode")) : nullptr;
		if (TestNotNull(TEXT("BP_Ship DefaultControlMode"), Property))
		{
			const EShipControlMode Mode = *Property->ContainerPtrToValuePtr<EShipControlMode>(ShipClass->GetDefaultObject());
			TestTrue(*FString::Printf(TEXT("BP_Ship default is %s"), *UEnum::GetValueAsString(Mode)), Mode == EShipControlMode::Drive);
		}
	});

	It("switches to Jet and back, and telemetry follows", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Jet);
		TickShip(0.1f);
		TestTrue(TEXT("Jet"), Ship->GetControlMode() == EShipControlMode::Jet && Ship->GetTelemetry().Mode == EShipControlMode::Jet);
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		TickShip(0.1f);
		TestTrue(TEXT("Outer Wilds"), Ship->GetControlMode() == EShipControlMode::OuterWilds && Ship->GetTelemetry().Mode == EShipControlMode::OuterWilds);
	});

	It("keeps the throttle when the active mode is selected again", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Jet);
		ThrottleUp(0.2f); // 0 -> 0.1
		Ship->SetControlMode(EShipControlMode::Jet);
		TickShip(0.1f);
		TestEqual(TEXT("throttle kept"), Ship->GetTelemetry().Throttle, 0.1f, 1e-4f);
	});

	It("re-derives the throttle from speed after a round trip through Outer Wilds", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Jet);
		ThrottleUp(0.2f);
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		Ship->SetControlMode(EShipControlMode::Jet);
		TickShip(0.1f);
		TestEqual(TEXT("throttle from rest"), Ship->GetTelemetry().Throttle, 0.f, 1e-6f);
	});

	It("switches to Drive and back, and telemetry follows", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		TickShip(0.1f);
		Ship->SetControlMode(EShipControlMode::Drive);
		TickShip(0.1f);
		TestTrue(TEXT("Drive"), Ship->GetControlMode() == EShipControlMode::Drive && Ship->GetTelemetry().Mode == EShipControlMode::Drive);
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		TickShip(0.1f);
		TestTrue(TEXT("Outer Wilds"), Ship->GetControlMode() == EShipControlMode::OuterWilds && Ship->GetTelemetry().Mode == EShipControlMode::OuterWilds);
	});

	It("flies the throttle and afterburner from the Drive input in Drive mode", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Drive);
		FDriveRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = true;
		Ship->SetDriveDebugInputOverride(true, Raw);
		TickShip(0.2f); // 0 -> 0.1
		TestEqual(TEXT("throttle"), Ship->GetTelemetry().Throttle, 0.1f, 1e-4f);
		TestTrue(TEXT("afterburner"), Ship->GetTelemetry().bAfterburner);
		TestFalse(TEXT("no free look"), Ship->GetTelemetry().bFreeLook);
	});

	It("ignores Jet input in Drive mode and Drive input in Jet mode", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Drive);
		ThrottleUp(0.5f);
		TestEqual(TEXT("Drive ignores Jet input"), Ship->GetTelemetry().Throttle, 0.f, 1e-6f);
		Ship->SetControlMode(EShipControlMode::Jet);
		DriveThrottleUp(0.5f);
		TestEqual(TEXT("Jet ignores Drive input"), Ship->GetTelemetry().Throttle, 0.f, 1e-6f);
	});

	It("keeps the throttle when Drive is selected again and re-derives it coming from Jet", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Drive);
		DriveThrottleUp(0.2f); // 0 -> 0.1
		Ship->SetControlMode(EShipControlMode::Drive);
		TickShip(0.1f);
		TestEqual(TEXT("throttle kept"), Ship->GetTelemetry().Throttle, 0.1f, 1e-4f);

		Ship->SetControlMode(EShipControlMode::Jet);
		ThrottleUp(0.2f);
		Ship->SetControlMode(EShipControlMode::Drive);
		TickShip(0.1f);
		TestEqual(TEXT("throttle from rest"), Ship->GetTelemetry().Throttle, 0.f, 1e-6f);
	});

	It("respawns in Drive mode keeping the mode", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::Drive);
		DriveThrottleUp(1.f);
		Ship->RespawnNow();
		TickShip(0.01f);
		TestTrue(TEXT("still Drive"), Ship->GetControlMode() == EShipControlMode::Drive);
		TestEqual(TEXT("throttle zeroed"), Ship->GetTelemetry().Throttle, 0.f, 1e-4f);
	});

	It("uses the code's Drive tuning without a tuning asset", [this]()
	{
		if (Ship)
		{
			TestEqual(TEXT("MaxPitch"), Ship->GetDriveParams().MaxPitch, FDriveControlParams().MaxPitch);
		}
	});

	It("brakes on the Outer Wilds brake key: the stick is ignored, the ship levels and the bottom thrusters fire", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		FShipRawInput Raw;
		Raw.Translate = FVector2D(0.0, 1.0);
		Raw.bBrake = true;
		Ship->SetDebugInputOverride(true, Raw);
		TickShip(0.1f);
		const FShipTelemetry T = Ship->GetTelemetry();
		TestTrue(TEXT("braking"), T.bBraking);
		TestTrue(TEXT("leveling"), T.bAutoLevel);
		// At rest with gravity on: only the bottom thrusters, carrying the weight (9.8 of UpAccel's 20).
		TestTrue(*FString::Printf(TEXT("gauge %s"), *T.ThrustInput.ToString()), T.ThrustInput.Equals(FVector(0.0, 0.0, 0.49), 1e-4));
		Ship->SetDebugInputOverride(true, FShipRawInput());
		TickShip(0.1f);
		TestFalse(TEXT("released"), Ship->GetTelemetry().bBraking);
	});

	It("ignores Jet input while in the Outer Wilds mode", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		ThrottleUp(0.5f);
		TestEqual(TEXT("throttle untouched"), Ship->GetTelemetry().Throttle, 0.f, 1e-6f);
	});
	It("charges on toggle, sustains warp, exits smoothly and resets on respawn", [this]()
	{
		if (!Ship) return;
		Ship->ToggleWarp();
		TickShip(0.5f);
		TestEqual(TEXT("no warp acceleration before charging finishes"), Ship->GetWarpAmount(), 0.f);
		for (int32 I = 0; I < 60; ++I) TickShip(0.1f);
		TestEqual(TEXT("sustained warp"), Ship->GetWarpAmount(), 1.f);
		Ship->ToggleWarp();
		TickShip(0.5f);
		TestTrue(TEXT("exit ramps down"), Ship->GetWarpAmount() > 0.f && Ship->GetWarpAmount() < 1.f);
		for (int32 I = 0; I < 30; ++I) TickShip(0.1f);
		TestEqual(TEXT("fully exited"), Ship->GetWarpAmount(), 0.f);
		Ship->ToggleWarp();
		for (int32 I = 0; I < 40; ++I) TickShip(0.1f);
		Ship->RespawnNow();
		TickShip(0.1f);
		TestEqual(TEXT("respawn cancels warp"), Ship->GetWarpAmount(), 0.f);
	});
	It("cancels charging and exits warp when switching modes", [this]()
	{
		if (!Ship) return;
		Ship->ToggleWarp();
		TickShip(0.5f);
		Ship->ToggleWarp();
		for (int32 I = 0; I < 40; ++I) TickShip(0.1f);
		TestEqual(TEXT("cancelled charge never enters warp"), Ship->GetWarpAmount(), 0.f);
		Ship->ToggleWarp();
		for (int32 I = 0; I < 40; ++I) TickShip(0.1f);
		Ship->SetControlMode(EShipControlMode::OuterWilds);
		for (int32 I = 0; I < 30; ++I) TickShip(0.1f);
		TestEqual(TEXT("mode switch exits warp"), Ship->GetWarpAmount(), 0.f);
	});
}

#endif
