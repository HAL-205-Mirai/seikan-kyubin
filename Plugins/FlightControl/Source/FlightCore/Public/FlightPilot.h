#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightInput.h"
#include "FlightLookMath.h"

/**
 * The game-thread flight state: trigger pull, afterburner and free look. Plain C++, tested without a pawn.
 */
struct FLIGHTCORE_API FFlightPilot
{
	/** The trigger pull last frame, [0, 1] (the readout's thrust bar). There is no throttle setting to keep. */
	float Thrust = 0.f;

	/** Lit: held with the trigger pulled. */
	bool bAfterburner = false;

	/** True while the view is being turned (right mouse button held or right stick deflected). */
	bool bFreeLook = false;

	/** How far the view is turned from centre (FlightLookMath::UpdateFreeLook). */
	FFlightFreeLook FreeLook;

	/** Respawning or resetting: thrust and afterburner off, view centred. */
	void Reset();

	/** One frame: shapes Raw (FlightControlMath::ShapeInput), updates the free look, returns the physics command. */
	FFlightCommand Update(const FFlightRawInput& Raw, float Dt, const FFlightBodyParams& P, const FFlightControlParams& C);
};
