#pragma once

#include "UObject/NameTypes.h"

/**
 * The reasons gameplay gives the ship's FOV overrides and input blocks.
 *
 * Every reason a feature passes to SetFOVOverride/ClearFOVOverride or BlockInput/UnblockInput gets a constant here, so
 * a typo fails to compile instead of silently doing nothing: the plugin logs a clear of a reason with no override and
 * an unblock of a reason with no block under LogFlightControl, but only a constant catches the typo before it runs.
 */
namespace SeikanShipReasons
{
	/** Aiming: eases the view to 107.51 degrees (see the ship README's field of view section). */
	inline const FName Aim{TEXT("Aim")};
}
