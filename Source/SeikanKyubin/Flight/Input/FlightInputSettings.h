#pragma once

#include "CoreMinimal.h"
#include "Flight/UI/FlightText.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FlightInputSettings.generated.h"

class UFlightSettingsSave;

/** The player's input settings: the UI language. One per local player; the pause menu reads and changes it. */
UCLASS()
class SEIKANKYUBIN_API UFlightInputSettings : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the language. */
	static const FString SaveSlot;

	/** Loads the saved language; without a save, the language follows the OS language. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	EFlightLanguage GetLanguage() const { return Language; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetLanguage(EFlightLanguage NewLanguage);

	/** Copies the settings into Save, as SaveSettings writes them (public for the spec, which must not touch the slot). */
	void WriteTo(UFlightSettingsSave& Save) const;

private:
	void SaveSettings() const;

	EFlightLanguage Language = EFlightLanguage::English;
	/** Set by Initialize: only a subsystem the engine created touches the save slot (a bare object in a test does not). */
	bool bPersistent = false;
};
