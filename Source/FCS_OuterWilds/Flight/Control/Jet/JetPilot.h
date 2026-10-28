#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/Jet/JetControlMath.h"

/**
 * The Jet mode's game-thread state: throttle setting, afterburner and free look (Drive mode uses it for the throttle
 * and afterburner only). Updated once per frame from raw input; produces the command the physics thread flies.
 * Plain C++ so it can be tested without a pawn.
 */
struct FCS_OUTERWILDS_API FJetPilot
{
	/** Throttle setting in [0, 1]; held when the throttle input is released. */
	float Throttle = 0.f;

	bool bAfterburner = false;

	/** True while the view is being turned (right mouse button held or right stick deflected). */
	bool bFreeLook = false;

	/** Free-look offset, deg: X = yaw right, Y = pitch up. */
	FVector2D FreeLookOffset = FVector2D::ZeroVector;

	/** Entering Jet or Drive mode: throttle from the forward speed so the switch does not lurch; view centred. */
	void Enter(const FVector& VelocityCmS, const FQuat& ControlWorld, const FJetControlParams& J);

	/** Leaving for the Outer Wilds mode: afterburner off, view centred. */
	void Exit();

	/** One frame: shapes Raw, advances throttle and free look, and returns the physics command. */
	FJetCommand Update(const FJetRawInput& Raw, float Dt, const FShipFlightParams& P, const FJetControlParams& J);
};
