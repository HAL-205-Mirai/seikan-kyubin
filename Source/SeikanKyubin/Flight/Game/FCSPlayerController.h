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

	/** Shows Label +Score on the HUD and starts or extends a x1 combo; no score is kept. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void PushHudScoreEvent(const FString& Label, int32 Score);

	/** This frame's HUD values: ship telemetry, aim and the pending events. UFlightHudDataSource calls it. */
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

	/** IMC_Global, added above the ship's mapping contexts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> GlobalContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UPauseMenuWidget> PauseMenuClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight|Overlay")
	TSubclassOf<UKeyOverlayWidget> KeyOverlayClass;

private:
	void TogglePauseMenu();
	void StartAim() { bAimHeld = true; }
	void StopAim() { bAimHeld = false; }

	bool bAimHeld = false;
	bool bWarnedNonPositiveScore = false;
	TArray<FHudEventLine> PendingHudEvents;
	int32 HudComboPool = 0;
	double HudComboEndTime = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UKeyOverlayWidget> KeyOverlay;
};
