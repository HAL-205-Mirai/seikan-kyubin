#pragma once

#include "UObject/NameTypes.h"

/**
 * The reasons gameplay gives the ship's carried velocities, speed overrides, steer biases, FOV overrides and input
 * blocks.
 *
 * Every reason a feature passes to SetCarryVelocity/ClearCarryVelocity, SetSpeedOverride/ClearSpeedOverride,
 * SetSteerBias/ClearSteerBias, SetFOVOverride/ClearFOVOverride or BlockInput/UnblockInput gets a constant here, so a
 * typo fails to compile instead of silently doing nothing: the plugin logs a clear of a reason with no value and an
 * unblock of a reason with no block under LogFlightControl, but only a constant catches the typo before it runs.
 */
namespace SKKBShipReasons
{
	/** Aiming: eases the view to 88 degrees and holds framing (see the ship README). */
	inline const FName Aim{TEXT("Aim")};

	/** The expressway flow's carried velocity, m/s. */
	inline const FName ExpresswayFlow{TEXT("ExpresswayFlow")};

	/** The shooting gate pull's carried velocity, m/s: brings the ship onto the gate's axis and draws it through the disc. */
	inline const FName ShootingGatePull{TEXT("ShootingGatePull")};

	/** The shooting gate snap's steer bias: turns the nose toward the gate direction the ship is drawn along. */
	inline const FName ShootingGateAlign{TEXT("ShootingGateAlign")};

	/** The expressway pull's carried velocity, m/s. */
	inline const FName ExpresswayPull{TEXT("ExpresswayPull")};

	/** The expressway slide's carried velocity, m/s: while riding, the player's stick slides the ship across the flow. */
	inline const FName ExpresswayStrafe{TEXT("ExpresswayStrafe")};

	/** The expressway hit's speed override: the absorbed speed running down to the ship's limit. */
	inline const FName ExpresswayHit{TEXT("ExpresswayHit")};

	/** The expressway flow's steer bias: while riding, the flow turns the nose toward its own direction. */
	inline const FName ExpresswayAlign{TEXT("ExpresswayAlign")};

	/** The expressway ride's input block: the afterburner, the handbrake and the stick's turn and pitch are silenced while riding. */
	inline const FName Expressway{TEXT("Expressway")};

	/** The view flow's input block and speed override while it controls the ship (menus and ending). */
	inline const FName ViewFlow{TEXT("ViewFlow")};
}
