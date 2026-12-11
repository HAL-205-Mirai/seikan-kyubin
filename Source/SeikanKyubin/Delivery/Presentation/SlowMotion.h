#pragma once

#include "CoreMinimal.h"

class USlowMotionPreset;

namespace SlowMotion
{
	/** Time dilation at ElapsedRealS after the trigger: StartScale eases to TimeScale, holds, then eases to 1. */
	SEIKANKYUBIN_API float ScaleAt(const USlowMotionPreset& Preset, float ElapsedRealS, float StartScale);
}
