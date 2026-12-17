#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FlightGraphicsSettings.generated.h"

class UGameUserSettings;

UENUM(BlueprintType)
enum class EFlightGraphicsPreset : uint8
{
	Auto,
	Low,
	Medium,
	High,
};

/** Only the player's choices are saved; transient console commands are never captured. */
UCLASS()
class SEIKANKYUBIN_API UFlightGraphicsSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Written as CurrentVersion; version 1 held only the preset and loads with the defaults for the rest. */
	static constexpr int32 CurrentVersion = 2;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	EFlightGraphicsPreset Preset = EFlightGraphicsPreset::Auto;

	/** Frames per second; 0 = no limit. */
	UPROPERTY()
	int32 FrameLimit = 60;

	UPROPERTY()
	bool bVSync = true;

	UPROPERTY()
	bool bMotionBlur = true;
};

/** The graphics choices of the game instance, retained across respawns and map travel. */
UCLASS()
class SEIKANKYUBIN_API UFlightGraphicsSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the graphics choices. */
	static const FString GraphicsSaveSlot;

	static constexpr int32 DefaultFrameLimit = 60;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Applies once after the local controller starts, including PIE, without saving transient render settings. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Graphics")
	bool EnsureApplied();

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	EFlightGraphicsPreset GetPreset() const { return Preset; }

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	EFlightGraphicsPreset GetEffectivePreset() const { return EffectivePreset; }

	/** Dedicated memory of the active rendering adapter, never shared/system RAM; -1 when unknown. */
	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	int64 GetDedicatedVideoMemoryMB() const { return DedicatedVideoMemoryMB; }

	/** Applies and saves the explicit player's choice, including clicks in PIE. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Graphics")
	bool SetPreset(EFlightGraphicsPreset NewPreset);

	/** Frames per second: 30, 60, 120 or 0 for no limit. */
	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	int32 GetFrameLimit() const { return FrameLimit; }

	/** Ignores a value other than 30, 60, 120 and 0; applies and saves otherwise. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Graphics")
	void SetFrameLimit(int32 NewLimit);

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	bool IsVSyncEnabled() const { return bVSync; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Graphics")
	void SetVSyncEnabled(bool bEnable);

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	bool IsMotionBlurEnabled() const { return bMotionBlur; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Graphics")
	void SetMotionBlurEnabled(bool bEnable);

	/** Memory is a conservative starting point, not a frame-rate benchmark. */
	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	static EFlightGraphicsPreset ResolveAutoPreset(int64 VideoMemoryMB);

	/** Takes the values of a loaded save (null: the defaults); an invalid value falls back to its default. Public for the spec. */
	void ReadFrom(const UFlightGraphicsSettingsSave* Saved);

	/** Copies the choices into Save, as the saving writes them (public for the spec, which must not touch the slot). */
	void WriteTo(UFlightGraphicsSettingsSave& Save) const;

private:
	void ReadDedicatedVideoMemory();
	bool ApplyPreset();
	/** Frame limit and vertical sync, the engine's apply, then the motion blur that the apply resets. */
	void ApplyDisplay(UGameUserSettings& Settings) const;
	void ApplyMotionBlur() const;
	void ApplyDisplayChange() const;
	void SaveSettings() const;

	EFlightGraphicsPreset Preset = EFlightGraphicsPreset::Auto;
	EFlightGraphicsPreset EffectivePreset = EFlightGraphicsPreset::Medium;
	int32 FrameLimit = DefaultFrameLimit;
	bool bVSync = true;
	bool bMotionBlur = true;
	int64 DedicatedVideoMemoryMB = -1;
	bool bApplied = false;
	/** Set by Initialize: only a subsystem the engine created touches the save slot and the engine settings (a bare object in a test does not). */
	bool bPersistent = false;
};
