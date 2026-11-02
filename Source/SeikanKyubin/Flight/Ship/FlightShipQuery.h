#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "FlightShipQuery.generated.h"

/**
 * What the game's HUD and pause menu ask of the player's ship, whichever ship flies: AShipPawn carries the
 * prototype's systems and ASeikanShipPawn (the plugin ship) does not, so the UI reads the answers instead of
 * Cast<AShipPawn>, which silently returned null on the plugin ship.
 */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UFlightShipQuery : public UInterface
{
	GENERATED_BODY()
};

/** What the game's HUD and pause menu ask of the player's ship, whichever ship flies. */
class SEIKANKYUBIN_API IFlightShipQuery
{
	GENERATED_BODY()

public:
	/** False for a ship without the prototype's control modes (the plugin ship): the pause menu's mode, overlay,
	 *  invert and sensitivity rows, key table and reset button, and the key overlay, are hidden for it. */
	virtual bool HasControlModes() const = 0;

	/** The prototype control mode; only meaningful when HasControlModes(). */
	virtual EShipControlMode GetControlMode() const = 0;

	/** Switches the prototype control mode; does nothing on a ship without control modes. */
	virtual void SetControlMode(EShipControlMode Mode) = 0;

	/** True while the delivery director drives the HUD (the key overlay and the warp status text step aside). */
	virtual bool IsDeliveryHUDActive() const = 0;

	/** The hold-to-respawn progress, 0..1. */
	virtual float GetRespawnProgress() const = 0;
};