#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UI/HudTypes.h"
#include "SKKBPlayerController.generated.h"

class UFlightInputSettings;
class UFlightGraphicsSettings;
class UInputAction;
class UInputMappingContext;
class UPauseMenuWidget;
class UDeliveryEventsComponent;
struct FDeliveryFact;

/**
 * Owns the pause menu. IA_Pause (in IMC_Global, above the ship's contexts) toggles it; while it is open
 * the game is paused, the cursor is shown and only IA_Pause still triggers.
 */
UCLASS()
class SEIKANKYUBIN_API ASKKBPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
    ASKKBPlayerController();

	/**
	 * This frame's HUD values: ship telemetry, aim and, when the ship has a score component, its snapshot and
	 * notices. UFlightHudDataSource calls it.
	 */
	void GatherHudFrame(FHudFrameInput& Out);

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

	/** This player's input settings (the language); null without a local player. */
	UFUNCTION(BlueprintPure, Category = "Flight|Settings")
	UFlightInputSettings* GetFlightInputSettings() const;

	UFUNCTION(BlueprintPure, Category = "Flight|Graphics")
	UFlightGraphicsSettings* GetFlightGraphicsSettings() const;

	const UInputAction* GetPauseAction() const { return PauseAction; }
	const UInputMappingContext* GetGlobalContext() const { return GlobalContext; }

	/**
	 * IA_Aim is held (right mouse, LT): the HUD shows aiming, the view narrows to AimFOVDeg, the chase camera loses its
	 * inertia, its framing is held, and a cargo launch aims at the camera's centre.
	 */
	bool IsAimHeld() const { return bAimHeld; }

	/** IA_Aim's press: sets the latch, the view override, framing hold and camera inertia block. */
	void StartAim();

	/** IA_Aim's release, and every path that takes the cursor from it: clears the latch, override, hold and block. */
	void StopAim();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** IA_Pause: Esc, P, gamepad Menu. Assigned on BP_SKKBPlayerController. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	/** IA_Aim: right mouse, LT. Held = HUD aiming. It does not consume input, so right mouse still free looks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	/** The ship's horizontal field of view while aiming, like UCameraComponent::FieldOfView. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "10", ClampMax = "170", Units = "deg"))
	float AimFOVDeg = 88.f;

	/** IMC_Global, added above the ship's mapping contexts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> GlobalContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UPauseMenuWidget> PauseMenuClass;

private:
	void TogglePauseMenu();

	/** Queues the HUD banner of this player's pickups and deliveries until the next GatherHudFrame. */
	void HandleDeliveryFact(const FDeliveryFact& Fact);

	bool bAimHeld = false;

	TWeakObjectPtr<UDeliveryEventsComponent> DeliveryEvents;
	FDelegateHandle DeliveryFactHandle;
	TArray<FHudBannerRequest> PendingHudBanners;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenu;
};
