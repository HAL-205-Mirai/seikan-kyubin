#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/UI/FlightText.h"
#include "InputCoreTypes.h"
#include "BindingCatalog.generated.h"

/** Which half of the key list a mapping belongs to. */
UENUM(BlueprintType)
enum class EBindingDevice : uint8
{
	KeyboardMouse,
	Gamepad,
};

/**
 * One player-rebindable mapping: a mapping in IMC_Ship (Outer Wilds), IMC_Jet (Jet) or IMC_Drive (Drive) whose Enhanced Input
 * player-mappable name is Name (set by Scripts/Editor/Setup/setup_input_assets.py).
 */
struct FBindingEntry
{
	FName Name;
	EShipControlMode Mode;
	EBindingDevice Device;
	/** The action, as the pause menu's key table names it. */
	EFlightText Label;
	FKey DefaultKey;
};

/** A key-list cell: a rebindable mapping (Mapping set), a fixed key shown as it is (Fixed set), or nothing. */
struct FBindingCell
{
	FName Mapping;
	FKey Fixed;

	bool IsRebindable() const { return !Mapping.IsNone(); }
	bool IsEmpty() const { return Mapping.IsNone() && !Fixed.IsValid(); }
};

/** A row of the pause menu's key table: one action and its keyboard/mouse and gamepad cells. */
struct FBindingMenuRow
{
	EFlightText Label;
	FBindingCell KeyboardMouse;
	FBindingCell Gamepad;
};

/** A line of the key overlay: a label and the keys after it (shown joined with " / "). */
struct FBindingOverlayLine
{
	EFlightText Label;
	TArray<FBindingCell> Cells;
};

/** The ship's rebindable mappings and how the pause menu and the key overlay lay them out. */
namespace BindingCatalog
{
	/** Every rebindable mapping: Outer Wilds 9 keyboard/mouse + 5 gamepad, Jet 13 + 8, Drive 9 + 5. */
	FCS_OUTERWILDS_API TConstArrayView<FBindingEntry> Entries();

	/** The entry named Name, or null. */
	FCS_OUTERWILDS_API const FBindingEntry* Find(FName Name);

	/** Name -> default key for every entry. */
	FCS_OUTERWILDS_API TMap<FName, FKey> DefaultKeys();

	/** The pause menu's key-table rows for Mode, top to bottom. */
	FCS_OUTERWILDS_API TArray<FBindingMenuRow> MenuRows(EShipControlMode Mode);

	/** The key overlay's lines for Mode on Device, top to bottom; the last line is the pause keys. */
	FCS_OUTERWILDS_API TArray<FBindingOverlayLine> OverlayLines(EShipControlMode Mode, EBindingDevice Device);
}
