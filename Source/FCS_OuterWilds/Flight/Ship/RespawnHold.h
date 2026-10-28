#pragma once

#include "CoreMinimal.h"

/**
 * Hold-to-respawn, so a brushed key does not throw the ship back to its start: the respawn key must be held for
 * HoldSeconds, then the hold fires once and waits for the key to be released before it can fire again.
 */
struct FCS_OUTERWILDS_API FRespawnHold
{
	static constexpr float HoldSeconds = 1.f;

	/** Advances the hold by Dt with the key's state; true on the frame the hold completes. */
	bool Update(bool bPressed, float Dt);

	/** 0 while the key is up or after the hold fired, rising to 1 as it completes (for the progress bar). */
	float GetProgress() const;

private:
	float Held = 0.f;
	bool bFired = false;
};
