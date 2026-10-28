#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "InputCoreTypes.h"
#include "FlightText.generated.h"

/** Language of the pause menu and the key overlay. English serves every system language except Japanese. */
UENUM(BlueprintType)
enum class EFlightLanguage : uint8
{
	English,
	Japanese,
};

/** Every string the pause menu and the key overlay show; the comment is the English text. */
enum class EFlightText : uint8
{
	Paused,            // PAUSED
	ControlMode,       // Control mode
	Language,          // Language
	KeyOverlay,        // Key overlay
	On,                // ON
	Off,               // OFF
	ControlsHeader,    // {0} controls
	KeyboardMouse,     // Keyboard/Mouse
	Gamepad,           // Gamepad
	PressKey,          // Press a key…
	CancelHint,        // Esc / P / Menu to cancel
	Reserved,          // {0} is reserved
	Assigned,          // "{0}" set to {1}
	Swapped,           // "{1}" is now on {2} ({0}: the key just bound, {1}: the action that gave it up, {2}: its new key)
	ResetMode,         // Reset {0} to defaults
	ResetDone,         // {0} reset to defaults
	Resume,            // RESUME
	RebindUnavailable, // Key rebinding is unavailable
	InvertY,           // Invert Y
	FlightPitch,       // Flight pitch
	Respawn,           // Respawn (the overlay's hold progress bar)
	MouseSensitivity,  // Mouse sensitivity
	// Actions: the pause menu's key table
	Forward,
	Back,
	Left,
	Right,
	Up,
	Down,
	Look,
	AutoLevel,
	Gravity,
	NoseDown,
	NoseUp,
	RollLeft,
	RollRight,
	YawLeft,
	YawRight,
	ThrottleUp,
	ThrottleDown,
	Afterburner,
	FreeLook,
	RespawnHold,
	BrakeHold,
	TurnLeft,
	TurnRight,
	Aim,
	// Key overlay lines
	Move,
	UpDown,
	NoseDownUp,
	RollLeftRight,
	YawLeftRight,
	ThrottleUpDown,
	PitchRoll,
	FreeLookHold,
	ForwardBack,
	TurnLeftRight,
	MoveTurn,
	Pause,
	Count
};

/**
 * The UI's strings in English and Japanese. Key names come from here too, never from FKey::GetDisplayName()
 * (which follows the editor's language).
 */
namespace FlightText
{
	/** Id's string in Language. Every id has a non-empty string in both languages. */
	FCS_OUTERWILDS_API FString Get(EFlightText Id, EFlightLanguage Language);

	/** Get with "{0}", "{1}", ... replaced by Args in order. */
	FCS_OUTERWILDS_API FString Format(EFlightText Id, EFlightLanguage Language, const TArray<FString>& Args);

	/**
	 * A short key name: "Space" / "スペース", "L-Shift", "RMB", "A", "RT", "Left stick"; the key's own name for the
	 * rest ("W", "F5"); "—" for no key.
	 */
	FCS_OUTERWILDS_API FString KeyLabel(const FKey& Key, EFlightLanguage Language);

	/** "OUTER WILDS", "JET" or "DRIVE", the same in both languages. */
	FCS_OUTERWILDS_API FString ModeName(EShipControlMode Mode);

	/** A language's name in itself, for its button: "English", "日本語". */
	FCS_OUTERWILDS_API FString LanguageName(EFlightLanguage Language);

	/** A multiplier as the menu shows it, the same in both languages: "1.00×", and "0.013×" below 0.1. */
	FCS_OUTERWILDS_API FString Multiplier(float Value);

	/** Japanese for a Japanese culture name ("ja", "ja-JP"), English for any other. */
	FCS_OUTERWILDS_API EFlightLanguage FromCulture(const FString& CultureName);
}
