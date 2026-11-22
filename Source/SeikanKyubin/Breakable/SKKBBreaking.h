#pragma once

#include "CoreMinimal.h"

class AActor;
class USKKBBreakableComponent;
class UWorld;

/**
 * The engine sweep behind a breaker, and the jump rule it shares with the score: a breakable breaks when the segment a
 * mover flew this frame runs through its collider. The sweep is the engine's; only the jump rule is pure arithmetic.
 */
namespace SKKBBreaking
{
	/**
	 * True when FromCm -> ToCm is farther than a frame of flight could carry the mover: the score's own rule
	 * (SKKBScoreComponent), in cm: |To - From| > max(2 * SpeedCmS * DeltaSeconds, 100 cm), strict. A relocation under
	 * the floor must still call ForgetPosition; one over it reads as a jump by itself.
	 */
	SEIKANKYUBIN_API bool IsJump(const FVector& FromCm, const FVector& ToCm, double SpeedCmS, double DeltaSeconds);

	/**
	 * Breaks every breakable whose collider a sphere of RadiusCm swept from FromCm to ToCm touches, nearest first.
	 * The sweep is an object-type multi sweep, so its hits are touches and never blocks: a blocking body on the way
	 * stops nothing. The breakable is the one on Hit.GetActor() whose GetCollider() is the primitive hit, so an actor
	 * may carry several; each breakable breaks at most once per call. Breaker is ignored by the sweep. Returns how many
	 * broke; OutBroken, when set, gets them in break order.
	 */
	SEIKANKYUBIN_API int32 BreakAlong(UWorld& World, const FVector& FromCm, const FVector& ToCm, double RadiusCm,
		AActor& Breaker, const FVector& BreakerVelocityCmS, TArray<USKKBBreakableComponent*>* OutBroken = nullptr);
}
