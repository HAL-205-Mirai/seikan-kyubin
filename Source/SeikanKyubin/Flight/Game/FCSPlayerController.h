#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UI/HudTypes.h"
#include "FCSPlayerController.generated.h"

class UFlightInputSettings;
class UFlightGraphicsSettings;
class UInputAction;
class UInputMappingContext;
class UKeyOverlayWidget;
class UPauseMenuWidget;
class UFlightPrototypeDebugWidget;

/**
 * Owns the pause menu. IA_Pause (in IMC_Global, above the ship's contexts) toggles it; while it is open
 * the game is paused, the cursor is shown and only IA_Pause still triggers.
 */
UCLASS()
class SEIKANKYUBIN_API AFCSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
    AFCSPlayerController();

	/**
	 * This frame's HUD values: ship telemetry, aim and, when the ship has a score component, its snapshot and
	 * notices. UFlightHudDataSource calls it.
	 */
	void GatherHudFrame(FHudFrameInput& Out);

    UFUNCTION(BlueprintCallable, Category="Flight|Debug") void TogglePrototypeDebug();
    UFUNCTION(BlueprintPure, Category="Flight|Debug") bool IsPrototypeDebugOpen() const;
    UFUNCTION(BlueprintPure, Category="Flight|Debug") UFlightPrototypeDebugWidget* GetPrototypeDebug() const { return PrototypeDebug; }
    UPROPERTY(Transient) TObjectPtr<UFlightPrototypeDebugWidget> PrototypeDebug;

	/** Pauses the game and shows the menu. Does nothing if it is already open. */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void OpenPauseMenu();

	/** Hides the menu and resumes. Does nothing if it is not open. */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void ClosePauseMenu();

	UFUNCTION(BlueprintPure, Category = "Pause")
	bool IsPauseMenuOpen() const;

	/** The pause menu this controller owns, created on the first OpenPauseMenu; null before it. */
	UFUNCTION(BlueprintPure, Category = "Pause")
	UPauseMenuWidget* GetPauseMenu() const { return PauseMenu; }

	/** This player's input settings (language, key overlay, bindings); null without a local player. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	UFlightInputSettings* GetFlightInputSettings() const;

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	UFlightGraphicsSettings* GetFlightGraphicsSettings() const;

	/** Every key and axis event, also while paused: reported to the device tracking, then handled as usual. */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	const UInputAction* GetPauseAction() const { return PauseAction; }
	const UInputMappingContext* GetGlobalContext() const { return GlobalContext; }

	/** The top-right key overlay (null before BeginPlay and on non-local controllers). */
	UFUNCTION(BlueprintPure, Category = "Flight|Overlay")
	UKeyOverlayWidget* GetKeyOverlay() const { return KeyOverlay; }

	TSubclassOf<UKeyOverlayWidget> GetKeyOverlayClass() const { return KeyOverlayClass; }

	/** IA_Aim is held (right mouse, LT): the HUD shows aiming, the view narrows to AimFOVDeg and a cargo launch aims at the camera's centre. */
	bool IsAimHeld() const { return bAimHeld; }

	/** IA_Aim's press: sets the latch and the ship's aim view override. */
	void StartAim();

	/** IA_Aim's release, and every path that takes the cursor from it: clears the latch and the override together. */
	void StopAim();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** IA_Pause: Esc, P, gamepad Menu. Assigned on BP_FCSPlayerController. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	/** IA_Aim: right mouse, LT. Held = HUD aiming. It does not consume input, so right mouse still free looks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	/** The ship's view while aiming; horizontal, like UCameraComponent::FieldOfView. 107.51 is 75 degrees vertical at 16:9. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "10", ClampMax = "170", Units = "deg"))
	float AimFOVDeg = 107.51f;

	/** IMC_Global, added above the ship's mapping contexts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> GlobalContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UPauseMenuWidget> PauseMenuClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight|Overlay")
	TSubclassOf<UKeyOverlayWidget> KeyOverlayClass;

private:
	void TogglePauseMenu();

	bool bAimHeld = false;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UKeyOverlayWidget> KeyOverlay;
};
