#include "Flight/UI/BindingDisplay.h"

FString BindingDisplay::CellText(const FBindingCell& Cell, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language)
{
	if (!Cell.IsRebindable())
	{
		return FlightText::KeyLabel(Cell.Fixed, Language); // an empty cell's invalid key reads "—"
	}
	if (const FKey* Key = CurrentKeys.Find(Cell.Mapping))
	{
		return FlightText::KeyLabel(*Key, Language);
	}
	const FBindingEntry* Entry = BindingCatalog::Find(Cell.Mapping);
	return FlightText::KeyLabel(Entry ? Entry->DefaultKey : EKeys::Invalid, Language);
}

FString BindingDisplay::ActionLabel(FName Mapping, EFlightLanguage Language)
{
	const FBindingEntry* Entry = BindingCatalog::Find(Mapping);
	return Entry ? FlightText::Get(Entry->Label, Language) : Mapping.ToString();
}

FString BindingDisplay::OverlayTitle(EShipControlMode Mode, EBindingDevice Device, EFlightLanguage Language)
{
	const EFlightText DeviceName = Device == EBindingDevice::Gamepad ? EFlightText::Gamepad : EFlightText::KeyboardMouse;
	return FString::Printf(TEXT("%s · %s"), *FlightText::ModeName(Mode), *FlightText::Get(DeviceName, Language));
}

TArray<TPair<FString, FString>> BindingDisplay::OverlayLines(EShipControlMode Mode, EBindingDevice Device, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language)
{
	TArray<TPair<FString, FString>> Lines;
	for (const FBindingOverlayLine& Line : BindingCatalog::OverlayLines(Mode, Device))
	{
		TArray<FString> Keys;
		for (const FBindingCell& Cell : Line.Cells)
		{
			Keys.Add(CellText(Cell, CurrentKeys, Language));
		}
		Lines.Emplace(FlightText::Get(Line.Label, Language), FString::Join(Keys, TEXT(" / ")));
	}
	return Lines;
}

FString BindingDisplay::OverlayText(EShipControlMode Mode, EBindingDevice Device, const TMap<FName, FKey>& CurrentKeys, EFlightLanguage Language)
{
	TArray<FString> Rows = { OverlayTitle(Mode, Device, Language) };
	for (const TPair<FString, FString>& Line : OverlayLines(Mode, Device, CurrentKeys, Language))
	{
		Rows.Add(Line.Key + TEXT("  ") + Line.Value);
	}
	return FString::Join(Rows, TEXT("\n"));
}
