#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FlightGraphicsSettings.generated.h"

UENUM(BlueprintType)
enum class EFlightGraphicsPreset : uint8
{
	Auto,
	Low,
	Medium,
	High,
};

/** Only the player's choice is saved; transient console commands are never captured. */
UCLASS()
class SEIKANKYUBIN_API UFlightGraphicsSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	EFlightGraphicsPreset Preset = EFlightGraphicsPreset::Auto;
};

/** One graphics choice per game instance, retained across respawns and map travel. */
UCLASS()
class SEIKANKYUBIN_API UFlightGraphicsSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the graphics preset. */
	static const FString GraphicsSaveSlot;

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

	/** Memory is a conservative starting point, not a frame-rate benchmark. */
	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	static EFlightGraphicsPreset ResolveAutoPreset(int64 VideoMemoryMB);

private:
	void ReadDedicatedVideoMemory();
	bool ApplyPreset();
	void SavePreset() const;

	EFlightGraphicsPreset Preset = EFlightGraphicsPreset::Auto;
	EFlightGraphicsPreset EffectivePreset = EFlightGraphicsPreset::Medium;
	int64 DedicatedVideoMemoryMB = -1;
	bool bApplied = false;
};
