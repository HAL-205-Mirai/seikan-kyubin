#pragma once

#include "CoreMinimal.h"

struct FHudFrameInput;
class USeikanScoreComponent;

/**
 * The score's side of the HUD gather. FillFrame is the notice queue's single consumer: it takes the queue and never
 * changes the score.
 */
namespace SeikanScoreHud
{
	/**
	 * One gather: takes up to the first settle or reset, then copies that boundary's coherent snapshot into Out, and
	 * maps the notices to the HUD's event lines, settle and reset flags.
	 */
	void FillFrame(USeikanScoreComponent& Score, FHudFrameInput& Out);
}
