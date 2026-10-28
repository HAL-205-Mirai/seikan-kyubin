#pragma once

#include "CoreMinimal.h"
#include "Flight/Input/BindingCatalog.h"
#include "Flight/UI/FlightText.h"

/** Text of the key lists: the pause menu's cells and the key overlay. */
namespace BindingDisplay
{
	/** A cell's key in Language: the mapping's key in CurrentKeys (else its catalog default), its fixed key, or "—". */
	FCS_OUTERWILDS_API FString CellText(const FBindingCell& Cell, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language);

	/** The action a mapping controls, for hints ("Yaw right"); the mapping's name if the catalog does not know it. */
	FCS_OUTERWILDS_API FString ActionLabel(FName Mapping, EFlightLanguage Language);

	/** The overlay heading: "JET · Keyboard/Mouse". */
	FCS_OUTERWILDS_API FString OverlayTitle(EShipControlMode Mode, EBindingDevice Device, EFlightLanguage Language);

	/** The overlay lines as (label, keys joined with " / "). */
	FCS_OUTERWILDS_API TArray<TPair<FString, FString>> OverlayLines(EShipControlMode Mode, EBindingDevice Device, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language);

	/** The title, then one "label  keys" line per overlay line, joined with newlines. */
	FCS_OUTERWILDS_API FString OverlayText(EShipControlMode Mode, EBindingDevice Device, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language);
}
