#include "Flight/Input/KeyRebind.h"

namespace
{
	bool IsTrigger(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_RightTrigger
			|| Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis;
	}
}

EBindingDevice KeyRebind::DeviceOf(const FKey& Key)
{
	return Key.IsGamepadKey() ? EBindingDevice::Gamepad : EBindingDevice::KeyboardMouse;
}

bool KeyRebind::IsCancelKey(const FKey& Key)
{
	return Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right;
}

bool KeyRebind::IsReservedKey(const FKey& Key)
{
	// The pause keys (IMC_Global) and the console key (DefaultInput.ini ConsoleKeys).
	return IsCancelKey(Key) || Key == EKeys::Tilde;
}

FKey KeyRebind::NormalizeCapturedKey(const FKey& Key)
{
	if (Key == EKeys::Gamepad_LeftTrigger)
	{
		return EKeys::Gamepad_LeftTriggerAxis;
	}
	if (Key == EKeys::Gamepad_RightTrigger)
	{
		return EKeys::Gamepad_RightTriggerAxis;
	}
	return Key;
}

ECaptureResult KeyRebind::ClassifyCapture(const FKey& Key, EBindingDevice Device)
{
	if (!Key.IsValid())
	{
		return ECaptureResult::Ignore;
	}
	if (IsCancelKey(Key))
	{
		return ECaptureResult::Cancel;
	}
	if (IsReservedKey(Key))
	{
		return ECaptureResult::Reserved;
	}
	if (Key.IsTouch() || Key.IsGesture() || DeviceOf(Key) != Device)
	{
		return ECaptureResult::Ignore;
	}
	if (IsTrigger(Key))
	{
		return ECaptureResult::Accept;
	}
	// Mouse movement and wheel, stick axes and stick directions are not buttons.
	return Key.IsAnalog() || Key.IsButtonAxis() ? ECaptureResult::Ignore : ECaptureResult::Accept;
}

FRebindPlan KeyRebind::PlanRebind(FName Mapping, const FKey& NewKey, const TMap<FName, FKey>& CurrentKeys)
{
	FRebindPlan Plan;
	const FBindingEntry* Entry = BindingCatalog::Find(Mapping);
	const FKey* OldKey = CurrentKeys.Find(Mapping);
	if (!Entry || !OldKey)
	{
		return Plan;
	}
	if (ClassifyCapture(NewKey, Entry->Device) != ECaptureResult::Accept)
	{
		Plan.Outcome = ERebindOutcome::Rejected;
		return Plan;
	}
	const FKey Key = NormalizeCapturedKey(NewKey);
	if (Key == *OldKey)
	{
		Plan.Outcome = ERebindOutcome::Unchanged;
		return Plan;
	}
	Plan.Outcome = ERebindOutcome::Assigned;
	Plan.Changes.Emplace(Mapping, Key);
	for (const FBindingEntry& Other : BindingCatalog::Entries())
	{
		const FKey* OtherKey = CurrentKeys.Find(Other.Name);
		if (Other.Name != Mapping && Other.Mode == Entry->Mode && Other.Device == Entry->Device && OtherKey && *OtherKey == Key)
		{
			Plan.Outcome = ERebindOutcome::Swapped;
			Plan.Changes.Emplace(Other.Name, *OldKey);
			Plan.SwappedWith = Other.Name;
			break;
		}
	}
	return Plan;
}
