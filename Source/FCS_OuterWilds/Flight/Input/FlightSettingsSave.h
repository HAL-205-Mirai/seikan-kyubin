#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/UI/FlightText.h"
#include "GameFramework/SaveGame.h"
#include "FlightSettingsSave.generated.h"

/** The saved UI settings (UFlightInputSettings::SaveSlot). The key bindings are saved separately, by Enhanced Input. */
UCLASS()
class FCS_OUTERWILDS_API UFlightSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Written as CurrentVersion; a save made before versions existed reads 0. */
	static constexpr int32 CurrentVersion = 1;

	/**
	 * Today's base mouse sensitivity over the one of saves before version 1: what the player set as 3x then is 1x now.
	 */
	static constexpr float OldMouseSensitivityRatio = 3.f;

	UPROPERTY()
	int32 SaveVersion = 0;

	UPROPERTY()
	EFlightLanguage Language = EFlightLanguage::English;

	UPROPERTY()
	bool bShowKeyOverlay = true;

	/**
	 * The one "Flight pitch" switch of saves made before each mode had its own: it inverted the Outer Wilds look and
	 * the Jet nose. Read on load (IsPitchInverted), never written.
	 */
	UPROPERTY()
	bool bInvertFlightPitch = false;

	UPROPERTY()
	bool bInvertOuterWildsPitch = false;

	UPROPERTY()
	bool bInvertJetPitch = false;

	UPROPERTY()
	bool bInvertDrivePitch = false;

	UPROPERTY()
	bool bInvertFreeLook = false;

	/** The mouse sensitivity multiplier, on the scale of SaveVersion (read it through GetMouseSensitivityScale). */
	UPROPERTY()
	float MouseSensitivityScale = 1.f;

	/**
	 * The saved multiplier on today's scale. A save from before version 1 has it divided by OldMouseSensitivityRatio, so
	 * the mouse turns as fast as before; its untouched 1x (not written) follows today's default instead.
	 */
	float GetMouseSensitivityScale() const;

	/** Mode's saved Invert Y, reading an older save's shared switch as Outer Wilds and Jet (Drive did not exist yet). */
	bool IsPitchInverted(EShipControlMode Mode) const;

	void SetPitchInverted(EShipControlMode Mode, bool bInverted);
};
