#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FlightTestPlayerController.generated.h"

class AFlightShipPawn;

/**
 * The test map's player controller: Tab or the pad's View button toggles the flight debug panel, Backspace or the
 * pad's Menu button puts the ship back where this controller first possessed it. Only the test game mode uses it.
 */
UCLASS()
class FLIGHTSHIP_API AFlightTestPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Puts the possessed flight ship back where it was when this controller first possessed it. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void ResetShipToSpawn();

	/** Toggles the flight debug panel on this controller's HUD. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void ToggleFlightDebug();

	/** True once a flight ship has been possessed and its transform kept as the spawn. */
	bool HasSpawnTransform() const { return bHasSpawnTransform; }

	/** The transform the first possessed flight ship had; identity until then. */
	FTransform GetSpawnTransform() const { return SpawnTransform; }

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	/** True once SpawnTransform holds the first possessed flight ship's transform. */
	bool bHasSpawnTransform = false;

	FTransform SpawnTransform;
};
