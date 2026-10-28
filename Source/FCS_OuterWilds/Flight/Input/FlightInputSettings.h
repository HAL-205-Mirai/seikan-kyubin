#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/Input/BindingCatalog.h"
#include "Flight/Input/KeyRebind.h"
#include "Flight/UI/FlightText.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FlightInputSettings.generated.h"

class UEnhancedInputUserSettings;
class UFlightSettingsSave;
class UInputAction;
struct FDriveControlParams;
struct FJetControlParams;
struct FShipFlightParams;

/**
 * The player's input settings: the UI language, the key overlay switch, the device used last, and the ship's key
 * bindings, which live in Enhanced Input's user settings (mapping names: BindingCatalog). One per local player;
 * the pause menu and the key overlay read and change it.
 */
UCLASS()
class FCS_OUTERWILDS_API UFlightInputSettings : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the language and the overlay switch. */
	static const FString SaveSlot;

	/** Bounds of the mouse sensitivity multiplier. */
	static constexpr float MinMouseSensitivityScale = 0.01f;
	static constexpr float MaxMouseSensitivityScale = 10.f;

	/**
	 * The pause menu slider's position (0..1) for a multiplier. Logarithmic, so every tenfold step takes the same room:
	 * 0.01x at the left end, 1x two thirds along, 10x at the right end.
	 */
	static float MouseSensitivityToSlider(float Scale);

	/** The multiplier at a slider position (0..1); the inverse of MouseSensitivityToSlider. */
	static float MouseSensitivityFromSlider(float Position);

	/** Loads the saved language and overlay switch; without a save, the language follows the OS language. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	EFlightLanguage GetLanguage() const { return Language; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetLanguage(EFlightLanguage NewLanguage);

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsKeyOverlayVisible() const { return bShowKeyOverlay; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetKeyOverlayVisible(bool bVisible);

	/**
	 * Mode's Invert Y, each mode on its own: the Outer Wilds look up/down, the Jet nose (stick and keys) or the Drive
	 * aim (mouse and right stick).
	 */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsPitchInverted(EShipControlMode Mode) const;

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetPitchInverted(EShipControlMode Mode, bool bInverted);

	/** Reverses the Jet free look's up/down. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsFreeLookInverted() const { return bInvertFreeLook; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetFreeLookInverted(bool bInverted);

	/** Multiplier on every mode's mouse sensitivity (Outer Wilds look, Jet free look, Drive aim); sticks are unaffected. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	float GetMouseSensitivityScale() const { return MouseSensitivityScale; }

	/** Sets the multiplier, clamped to its bounds; applies at once. bSave: also write the save (not while dragging). */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetMouseSensitivityScale(float Scale, bool bSave = true);

	/**
	 * Applies the player's settings on top of the tuning: each mode's invert switch that is on flips that mode's tuned
	 * direction, and the mouse sensitivity multiplier scales every mode's mouse sensitivity (Drive uses the Outer
	 * Wilds value).
	 */
	void ApplyToTuning(FShipFlightParams& Params, FJetControlParams& JetParams, FDriveControlParams& DriveParams) const;

	/** The device the player used last (keyboard/mouse until a gamepad is used). */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	EBindingDevice GetActiveDevice() const { return ActiveDevice; }

	/** Feeds one key or axis event to the device tracking (Amount: the axis value; ignored for buttons). */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void ReportInput(FKey Key, float Amount);

	/** True when Enhanced Input user settings exist and hold every catalog mapping, so keys can be rebound. */
	UFUNCTION(BlueprintPure, Category = "Flight|Bindings")
	bool CanRebind() const;

	/** The key Mapping uses now (the player's choice or its default); the catalog default when rebinding is unavailable. */
	UFUNCTION(BlueprintPure, Category = "Flight|Bindings")
	FKey GetKey(FName Mapping) const;

	/** GetKey for every catalog mapping. */
	TMap<FName, FKey> GetCurrentKeys() const;

	/**
	 * Gives Mapping the key NewKey (a trigger's digital key becomes its axis), swapping with the mapping of the same
	 * mode and device that had it. Applies at once and saves.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight|Bindings")
	ERebindOutcome Rebind(FName Mapping, FKey NewKey, FName& SwappedWith);

	/** Restores the default key of every mapping of Mode. Applies at once and saves. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Bindings")
	void ResetMode(EShipControlMode Mode);

	/** Copies the settings into Save, as SaveSettings writes them (public for the spec, which must not touch the slot). */
	void WriteTo(UFlightSettingsSave& Save) const;

	/** The keys Enhanced Input maps to Action right now (the active contexts, after rebinds). */
	UFUNCTION(BlueprintPure, Category = "Flight|Bindings")
	TArray<FKey> GetLiveKeys(const UInputAction* Action) const;

private:
	UEnhancedInputUserSettings* GetUserSettings() const;
	void SaveSettings() const;

	EFlightLanguage Language = EFlightLanguage::English;
	bool bShowKeyOverlay = true;
	bool bInvertOuterWildsPitch = false;
	bool bInvertJetPitch = false;
	bool bInvertDrivePitch = false;
	bool bInvertFreeLook = false;
	float MouseSensitivityScale = 1.f;
	EBindingDevice ActiveDevice = EBindingDevice::KeyboardMouse;
	/** Set by Initialize: only a subsystem the engine created touches the save slot (a bare object in a test does not). */
	bool bPersistent = false;
};
