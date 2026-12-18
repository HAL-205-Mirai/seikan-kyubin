#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FlightInputSettings.generated.h"

class UFlightSettingsSave;

/** The player's saved settings: the Y-axis inversion and the left stick's sensitivity level. One per local player; the menus read and change them. */
UCLASS()
class SEIKANKYUBIN_API UFlightInputSettings : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the settings. */
	static const FString SaveSlot;

	static constexpr int32 MinStickSensitivity = 1;
	static constexpr int32 MaxStickSensitivity = 10;
	static constexpr int32 DefaultStickSensitivity = 5;

	/** Loads the saved settings; the game's player controller applies them with EnsureApplied. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Applies the saved inversion and stick sensitivity to the flight player settings after the game's controller starts. */
	void EnsureApplied() const;

	/** False: stick forward raises the nose. True: stick forward lowers it. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsPitchInverted() const { return bInvertPitch; }

	/** Stores the inversion, applies it to the ship's player settings and saves. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetInvertPitch(bool bInvert);

	/** Level 1 to 10 of the left stick's response; a higher level responds quicker. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	int32 GetStickSensitivity() const { return StickSensitivity; }

	/** Clamps to the level range, applies it to the ship's player settings and saves. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetStickSensitivity(int32 Level);

	/** The multiplier of the stick's response exponent: 1 at the default level, smaller above it. */
	static float SteerExponentScaleFor(int32 Level);

	/** Takes the values of a loaded save (null: the defaults), clamped; public for the spec. */
	void ReadFrom(const UFlightSettingsSave* Saved);

	/** Copies the settings into Save, as SaveSettings writes them (public for the spec, which must not touch the slot). */
	void WriteTo(UFlightSettingsSave& Save) const;

private:
	void SaveSettings() const;
	void ApplyInvertPitch() const;
	void ApplyStickSensitivity() const;

	bool bInvertPitch = false;
	int32 StickSensitivity = DefaultStickSensitivity;
	/** Set by Initialize: only a subsystem the engine created touches the save slot (a bare object in a test does not). */
	bool bPersistent = false;
};
