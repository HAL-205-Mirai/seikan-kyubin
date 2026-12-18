#pragma once

#include "CoreMinimal.h"

/** The full screen switch of the pause menu. */
namespace FlightWindowMode
{
	/** The real window mode: Alt+Enter and F11 are reflected. In the editor it is the mode value of the user settings. */
	SEIKANKYUBIN_API bool IsFullscreen();

	/** On: borderless at the desktop resolution. Off: a 1280x720 window. In the editor only the mode value changes. */
	SEIKANKYUBIN_API void SetFullscreen(bool bFullscreen);
}
