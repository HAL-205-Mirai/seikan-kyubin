#pragma once

#include "CoreMinimal.h"
#include "Flight/Input/BindingCatalog.h"
#include "InputCoreTypes.h"
#include "KeyRebind.generated.h"

/** What a rebind did. */
UENUM(BlueprintType)
enum class ERebindOutcome : uint8
{
	/** The mapping took the new key. */
	Assigned,
	/** The mapping took the new key; the mapping of the same mode and device that had it took the old key. */
	Swapped,
	/** The mapping already had the key. */
	Unchanged,
	/** The mapping cannot take the key: reserved, of the other device, or not a button. */
	Rejected,
	/** No such mapping, or key rebinding is unavailable (no Enhanced Input user settings). */
	Unavailable,
};

/** What a key capture does with a pressed key. */
enum class ECaptureResult : uint8
{
	/** Bind it (after NormalizeCapturedKey). */
	Accept,
	/** Keep waiting: the other device's key, an axis, the mouse wheel, a stick direction. */
	Ignore,
	/** Keep waiting and say the key is reserved. */
	Reserved,
	/** Stop waiting: a pause key. */
	Cancel,
};

/** The key changes one rebind makes. */
struct FRebindPlan
{
	ERebindOutcome Outcome = ERebindOutcome::Unavailable;
	/** Mapping -> key to set, in order. Empty unless Assigned or Swapped. */
	TArray<TPair<FName, FKey>> Changes;
	/** The mapping that took the old key (Swapped only). */
	FName SwappedWith;
};

/** The rules of rebinding: which keys a cell takes and how a rebind resolves a key that is already in use. */
namespace KeyRebind
{
	FCS_OUTERWILDS_API EBindingDevice DeviceOf(const FKey& Key);

	/** Keys no mapping may take: the pause keys (Esc, P, gamepad Menu) and the console key (`). */
	FCS_OUTERWILDS_API bool IsReservedKey(const FKey& Key);

	/** Keys that cancel a capture: the pause keys. */
	FCS_OUTERWILDS_API bool IsCancelKey(const FKey& Key);

	/** A pulled trigger's digital key becomes its analog axis; any other key is returned as it is. */
	FCS_OUTERWILDS_API FKey NormalizeCapturedKey(const FKey& Key);

	/** What a capture on a Device cell does with a pressed Key. */
	FCS_OUTERWILDS_API ECaptureResult ClassifyCapture(const FKey& Key, EBindingDevice Device);

	/**
	 * How to give Mapping the key NewKey, given every mapping's current key: Rejected unless ClassifyCapture accepts
	 * NewKey for Mapping's device; a trigger is stored as its axis; a key held by another mapping of the same mode
	 * and device is swapped (that mapping gets Mapping's old key).
	 */
	FCS_OUTERWILDS_API FRebindPlan PlanRebind(FName Mapping, const FKey& NewKey, const TMap<FName, FKey>& CurrentKeys);
}
