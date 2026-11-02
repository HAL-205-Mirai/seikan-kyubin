#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "FlightInput.h"
#include "FlightShipPawn.h"

/**
 * The flight-ship specs' shared world setup and helpers: a bare game world (with InitializeActorsForPlay for the
 * specs that dispatch hits) and a ship with no mesh (so no physics body), ticked by hand. The pawn and API specs both
 * include this.
 */
namespace FlightShipTest
{
	/** A bare game world: no game mode, no controller. The spec destroys it in AfterEach. */
	inline UWorld* CreateWorld()
	{
		return UWorld::CreateWorld(EWorldType::Game, false);
	}

	/**
	 * Initializes the world's actors for play. Without it AActor::ProcessEvent drops a delegate-dispatched UFUNCTION
	 * call (e.g. the ship's OnMeshHit bound in BeginPlay), so a broadcast hit silently does nothing. The pawn spec
	 * never dispatches a hit and keeps using the bare world.
	 */
	inline void InitializeActorsForPlay(UWorld* World)
	{
		if (World)
		{
			World->InitializeActorsForPlay(FURL());
		}
	}

	/** Spawns the world's ship; nullptr when the world is gone. */
	inline AFlightShipPawn* SpawnShip(UWorld* World)
	{
		return World ? World->SpawnActor<AFlightShipPawn>() : nullptr;
	}

	/** AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	inline void TickShip(AFlightShipPawn* Ship, float Dt)
	{
		static_cast<AActor*>(Ship)->Tick(Dt);
	}

	/** Holds Raw as the player's input (the debug override) and ticks Seconds. */
	inline void Input(AFlightShipPawn* Ship, const FFlightRawInput& Raw, float Seconds)
	{
		Ship->SetDebugInputOverride(true, Raw);
		TickShip(Ship, Seconds);
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
