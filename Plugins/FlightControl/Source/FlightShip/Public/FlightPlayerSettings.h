#pragma once

#include "CoreMinimal.h"
#include "FlightControlParams.h"
#include "FlightInputDevice.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "FlightPlayerSettings.generated.h"

class IInputProcessor;

/**
 * The player's flight preferences, applied to the flight every frame: the game's own settings screen sets them (the
 * plugin keeps no save). Also tracks the device the player used last.
 */
UCLASS()
class FLIGHTSHIP_API UFlightPlayerSettings : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetInvertPitch(bool bInvert);

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsPitchInverted() const { return bInvertPitch; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetInvertFreeLook(bool bInvert);

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	bool IsFreeLookInverted() const { return bInvertFreeLook; }

	/** Multiplies the mouse free-look sensitivity; clamped to [0.1, 10]; 1 = the tuning's value. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetMouseSensitivityScale(float Scale);

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	float GetMouseSensitivityScale() const { return MouseSensitivityScale; }

	/** Multiplies the left stick's response exponent (pitch and turn); clamped to [0.1, 10]; 1 = the tuning's value, below 1 = a quicker response. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Settings")
	void SetSteerExponentScale(float Scale);

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	float GetSteerExponentScale() const { return SteerExponentScale; }

	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	EFlightInputDevice GetActiveDevice() const { return ActiveDevice; }

	/** Flips bInvertPitch / bInvertFreeLookPitch when the switches are on; scales FreeLookSensitivity (not FreeLookStickRate) and multiplies SteerExponentScale. */
	void ApplyTo(FFlightControlParams& C) const;

	/** Registers an IInputProcessor that feeds FlightInputDevice::Update, only when FSlateApplication::IsInitialized(). */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Unregisters the input processor if it was registered. */
	virtual void Deinitialize() override;

private:
	friend class FFlightInputProcessor;

	/** Feeds one key or axis event to the device tracking (Amount: the axis value; ignored for buttons). */
	void ReportInput(const FKey& Key, float Amount);

	bool bInvertPitch = false;
	bool bInvertFreeLook = false;
	float MouseSensitivityScale = 1.f;
	float SteerExponentScale = 1.f;
	EFlightInputDevice ActiveDevice = EFlightInputDevice::KeyboardMouse;
	/** The Slate input processor that feeds ReportInput; set by Initialize, cleared by Deinitialize. */
	TSharedPtr<IInputProcessor> InputProcessor;
};
