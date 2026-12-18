#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** The pause menu's input rules, kept out of the widget so they can be tested without a viewport. */
namespace PauseMenuInput
{
	/** Keys that close the menu from inside it: Esc, P, gamepad Menu and gamepad B. */
	SEIKANKYUBIN_API bool IsCloseKey(const FKey& Key);

	/**
	 * Closes the menu on the release of a close key whose first press the menu saw. Key repeats and the
	 * release of the press that opened the menu are ignored: otherwise a held pause key closes the menu on
	 * its first repeat, the next repeat reaches the viewport as a fresh IA_Pause press, and the menu flickers.
	 */
	struct SEIKANKYUBIN_API FCloseKeyLatch
	{
		/** True when Key is a close key, which the menu should swallow. */
		bool OnKeyDown(const FKey& Key, bool bRepeat);

		/** True when the menu should close now. */
		bool OnKeyUp(const FKey& Key);

		/** Forgets any press seen before (call when the menu opens). */
		void Reset() { Pressed = FKey(); }

	private:
		FKey Pressed;
	};

	/**
	 * The first moments after the menu opens: a confirm does nothing, so the press that was held in flight cannot
	 * press a button. Navigation stays allowed.
	 */
	struct SEIKANKYUBIN_API FOpenGuard
	{
		static constexpr double DurationSeconds = 0.3;

		/** Call when the menu opens, with the wall-clock time (the world is paused). */
		void Start(double NowSeconds)
		{
			OpenedAtSeconds = NowSeconds;
			bStarted = true;
		}

		bool IsActive(double NowSeconds) const { return bStarted && NowSeconds - OpenedAtSeconds < DurationSeconds; }

		/** True when a confirm key press must be swallowed: during the guard, and for every repeat (a key held from before). */
		bool SwallowsAccept(double NowSeconds, bool bRepeat) const { return bRepeat || IsActive(NowSeconds); }

	private:
		double OpenedAtSeconds = 0.0;
		bool bStarted = false;
	};
}
