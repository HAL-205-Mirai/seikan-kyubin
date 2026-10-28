#pragma once

#include "CoreMinimal.h"
#include "Flight/Input/BindingCatalog.h"
#include "Flight/Input/KeyRebind.h"
#include "InputCoreTypes.h"

/** The pause menu's input rules, kept out of the widget so they can be tested without a viewport. */
namespace PauseMenuInput
{
	/** Keys that close the menu from inside it: Esc, P, gamepad Menu and gamepad B. */
	FCS_OUTERWILDS_API bool IsCloseKey(const FKey& Key);

	/**
	 * Closes the menu on the release of a close key whose first press the menu saw. Key repeats and the
	 * release of the press that opened the menu are ignored: otherwise a held pause key closes the menu on
	 * its first repeat, the next repeat reaches the viewport as a fresh IA_Pause press, and the menu flickers.
	 */
	struct FCS_OUTERWILDS_API FCloseKeyLatch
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
	 * Waiting for the new key of one key-table cell. While active the menu hands it every press before any button
	 * sees it: a key of the cell's device is taken, the pause keys cancel, anything else keeps it waiting.
	 */
	struct FCS_OUTERWILDS_API FKeyCapture
	{
		struct FResult
		{
			ECaptureResult Kind = ECaptureResult::Ignore;
			/** The cell's mapping (Accept and Cancel). */
			FName Mapping;
			/** The key to bind, a trigger already as its analog axis (Accept). */
			FKey Key;
		};

		/** Starts waiting for Mapping's new key (forgets any earlier capture). */
		void Begin(FName InMapping, EBindingDevice InDevice);

		bool IsActive() const { return !Mapping.IsNone(); }
		FName GetMapping() const { return Mapping; }

		/** A press: Accept and Cancel end the capture; Ignore while idle and on repeats. */
		FResult OnKeyDown(const FKey& Key, bool bRepeat);

		/** True for the release of the press that ended the capture; the menu swallows it so it cannot close the menu. */
		bool OnKeyUp(const FKey& Key);

		/**
		 * True for a repeat of the key that ended the capture while it is still held: the menu swallows it, or the held
		 * key (gamepad A, Enter) would press the focused cell again and restart the capture. A fresh press ends the hold.
		 */
		bool IsHeldAfterCapture(const FKey& Key, bool bRepeat);

		void Reset();

	private:
		FName Mapping;
		EBindingDevice Device = EBindingDevice::KeyboardMouse;
		FKey EndedBy;
	};

	/**
	 * Swallows button clicks right after a capture ended on a mouse button. Slate routes a double-click's second press
	 * to buttons with no preview step, so it would otherwise press whatever sits under the cursor (Reset, Resume).
	 */
	struct FCS_OUTERWILDS_API FClickGuard
	{
		/** At least the platform's double-click time (500 ms by default on Windows). */
		static constexpr double Seconds = 0.5;

		void Block(double Now) { Until = Now + Seconds; }
		bool Allows(double Now) const { return Now >= Until; }

	private:
		double Until = 0.0;
	};
}
