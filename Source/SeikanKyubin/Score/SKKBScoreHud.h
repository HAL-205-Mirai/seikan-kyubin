#pragma once

#include "CoreMinimal.h"

struct FHudFrameInput;
class USKKBScoreComponent;

/** The score's side of the legacy HUD gather. It reads the live snapshot and never touches the notice queue or the score. */
namespace SKKBScoreHud
{
	/** Copies the live snapshot into Out. Events, settles and resets are the notice queue's, which the new HUD reads. */
	void FillFrame(const USKKBScoreComponent& Score, FHudFrameInput& Out);
}
