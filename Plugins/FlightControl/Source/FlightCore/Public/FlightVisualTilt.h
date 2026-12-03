#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightInput.h"

/**
 * The model's tilt: a roll and an extra pitch that follow the left stick, shown on the visible ship only (the body,
 * its collision and the camera stay as they are). Game thread; plain C++ so it can be tested without a pawn.
 */
struct FLIGHTCORE_API FFlightVisualTilt
{
	/** Model roll, deg: + = right wing down. */
	float RollDeg = 0.f;

	/** Extra model pitch, deg: + = nose up. */
	float PitchDeg = 0.f;

	/** Back to no tilt at once (respawning). */
	void Reset();

	/**
	 * Eases toward Cmd.Turn x MaxVisualRoll and Cmd.Pitch x MaxVisualPitch (both clamped to FlightCoreLimits) at
	 * VisualTiltSpeed. BodyPitchDeg is the body's world pitch (+ = nose up): the extra pitch is held inside the window
	 * that ±MaxPitch leaves around the body's pitch, so body pitch + model pitch never passes the limit; at the limit
	 * the model adds none, and if the body is past it the model pulls back.
	 */
	void Update(const FFlightCommand& Cmd, float BodyPitchDeg, float Dt, const FFlightControlParams& C);

	/**
	 * The visible mesh's rotation relative to the body's mesh: pitch first, then roll about the pitched nose, both in the
	 * control frame, carried into the mesh frame (MeshFromControl x tilt x MeshFromControl^-1). Identity with no tilt.
	 * ControlFrameOffset is applied after the tilt, also in the control frame: a roll offset turns about the tilted nose.
	 */
	FQuat MeshRotation(const FFlightBodyParams& P, const FQuat& ControlFrameOffset = FQuat::Identity) const;
};
