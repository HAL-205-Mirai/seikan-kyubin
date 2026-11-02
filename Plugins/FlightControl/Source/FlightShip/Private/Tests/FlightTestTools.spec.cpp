#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "FlightDebugHUD.h"
#include "FlightShipPawn.h"
#include "FlightShipTestListener.h"
#include "FlightShipTestWorld.h"
#include "FlightTestPlayerController.h"
#include "GameFramework/Pawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightTestToolsSpec, "FlightControl.Ship.FlightTestTools",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;
	AFlightTestPlayerController* Controller = nullptr;
	UFlightShipTestListener* Listener = nullptr;

	/** Where the ship sits when the controller first possesses it. */
	static FTransform Spawn()
	{
		return FTransform(FRotator(0.0, 45.0, 0.0), FVector(100.0, 200.0, 3000.0));
	}

END_DEFINE_SPEC(FFlightTestToolsSpec)

void FFlightTestToolsSpec::Define()
{
	BeforeEach([this]()
	{
		// The ship and API specs' bare world, plus the test map's controller.
		World = FlightShipTest::CreateWorld();
		Ship = FlightShipTest::SpawnShip(World);
		Controller = World ? World->SpawnActor<AFlightTestPlayerController>() : nullptr;
		if (!Ship)
		{
			return;
		}
		Listener = NewObject<UFlightShipTestListener>(Ship);
		Ship->OnReset.AddDynamic(Listener, &UFlightShipTestListener::OnReset);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		Controller = nullptr;
		Listener = nullptr;
	});

	It("remembers the flight ship's transform when it is first possessed", [this]()
	{
		if (!Ship || !Controller)
		{
			return;
		}
		Ship->TeleportTo(Spawn());
		Controller->Possess(Ship);
		TestTrue(TEXT("has a spawn transform"), Controller->HasSpawnTransform());
		TestTrue(TEXT("the spawn is where the ship was"), Controller->GetSpawnTransform().GetLocation().Equals(Ship->GetActorLocation(), 1e-3));
	});

	It("puts the ship back where it spawned and says so", [this]()
	{
		if (!Ship || !Controller || !Listener)
		{
			return;
		}
		const FTransform Where = Spawn();
		Ship->TeleportTo(Where);
		Controller->Possess(Ship);
		// Moved and turned away from the spawn (45 deg yaw), so the reset has to bring the rotation back too.
		const FTransform Moved(FRotator(0.0, 135.0, 0.0), Where.GetLocation() + FVector(1000.0, 0.0, 0.0));
		Ship->TeleportTo(Moved);
		TestTrue(TEXT("moved 10 m away"), Ship->GetActorLocation().Equals(Moved.GetLocation(), 1e-3));
		TestTrue(TEXT("turned away"), Ship->GetActorRotation().Equals(Moved.GetRotation().Rotator(), 1e-3));
		Controller->ResetShipToSpawn();
		TestTrue(TEXT("back at the spawn"), Ship->GetActorLocation().Equals(Where.GetLocation(), 1e-3));
		TestTrue(TEXT("facing the spawn's way"), Ship->GetActorRotation().Equals(Where.GetRotation().Rotator(), 1e-3));
		TestEqual(TEXT("reset event"), Listener->ResetCount, 1);
	});

	It("keeps the first spawn transform when the ship is possessed again", [this]()
	{
		if (!Ship || !Controller)
		{
			return;
		}
		const FTransform Where = Spawn();
		Ship->TeleportTo(Where);
		Controller->Possess(Ship);
		// Moved and turned away from the spawn (45 deg yaw), so the second possess must keep the first rotation too.
		const FTransform Moved(FRotator(0.0, 135.0, 0.0), Where.GetLocation() + FVector(1000.0, 0.0, 0.0));
		Ship->TeleportTo(Moved);
		TestTrue(TEXT("turned away"), Ship->GetActorRotation().Equals(Moved.GetRotation().Rotator(), 1e-3));
		Controller->Possess(Ship);
		TestTrue(TEXT("the first spawn is kept"), Controller->GetSpawnTransform().GetLocation().Equals(Where.GetLocation(), 1e-3));
		TestTrue(TEXT("the first spawn's heading is kept"), Controller->GetSpawnTransform().GetRotation().Rotator().Equals(Where.GetRotation().Rotator(), 1e-3));
	});

	It("does nothing without a pawn", [this]()
	{
		if (!Controller)
		{
			return;
		}
		TestFalse(TEXT("nothing possessed yet"), Controller->HasSpawnTransform());
		Controller->ResetShipToSpawn();
		Controller->ToggleFlightDebug(); // no HUD in this world: nothing to toggle
		TestNull(TEXT("still no pawn"), Controller->GetPawn());
	});

	It("toggles the debug panel", [this]()
	{
		AFlightDebugHUD* HUD = World ? World->SpawnActor<AFlightDebugHUD>() : nullptr;
		if (!TestNotNull(TEXT("debug HUD"), HUD))
		{
			return;
		}
		TestTrue(TEXT("shown by default"), HUD->bShowFlightDebug);
		HUD->ToggleFlightDebug();
		TestFalse(TEXT("hidden after one toggle"), HUD->bShowFlightDebug);
		HUD->ToggleFlightDebug();
		TestTrue(TEXT("shown again after two"), HUD->bShowFlightDebug);
	});

	It("draws no panel without an owning pawn", [this]()
	{
		AFlightDebugHUD* HUD = World ? World->SpawnActor<AFlightDebugHUD>() : nullptr;
		if (!TestNotNull(TEXT("debug HUD"), HUD))
		{
			return;
		}
		TestFalse(TEXT("no owning pawn, no panel"), HUD->ShouldDrawFlightDebug());
	});

	It("draws the panel only over a flight ship", [this]()
	{
		AFlightDebugHUD* HUD = World ? World->SpawnActor<AFlightDebugHUD>() : nullptr;
		APawn* PlainPawn = World ? World->SpawnActor<APawn>() : nullptr;
		if (!TestNotNull(TEXT("debug HUD"), HUD) || !TestNotNull(TEXT("plain pawn"), PlainPawn) || !Ship || !Controller)
		{
			return;
		}
		Controller->Possess(Ship);
		HUD->PlayerOwner = Controller;
		TestTrue(TEXT("the flight ship gets the panel"), HUD->ShouldDrawFlightDebug());
		HUD->ToggleFlightDebug();
		TestFalse(TEXT("toggled off, no panel"), HUD->ShouldDrawFlightDebug());
		HUD->ToggleFlightDebug();
		Controller->Possess(PlainPawn);
		TestFalse(TEXT("a plain pawn gets no panel"), HUD->ShouldDrawFlightDebug());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
