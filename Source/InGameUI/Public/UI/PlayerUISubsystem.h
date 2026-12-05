#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PlayerUISubsystem.generated.h"

class UFlightHUDWidget;
class UHudDataSource;
class UPlayerUIRoot;
class UUserWidget;

/** Owns the local player's UI root and the layers in it; the root follows the player's current controller. */
UCLASS(Config = Game)
class INGAMEUI_API UPlayerUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** The old flight HUD; null while no root exists. */
	UFlightHUDWidget* GetFlightHud() const { return FlightHud; }

private:
	void CreateRootFor(APlayerController* PlayerController);
	void RemoveRoot();
	/** Applies skkb.HudRevamp: 0 old HUD only, 1 both, 2 new HUD only. */
	void ApplyRevampMode();

	UPROPERTY(Config)
	TSoftClassPtr<UPlayerUIRoot> RootClass;

	UPROPERTY(Config)
	TSoftClassPtr<UFlightHUDWidget> HudClass;

	/** What feeds the HUD; unset uses the PIE mock. */
	UPROPERTY(Config)
	TSoftClassPtr<UHudDataSource> DataSourceClass;

	/** The new HUD layer; unset keeps the old HUD alone. */
	UPROPERTY(Config)
	TSoftClassPtr<UUserWidget> RevampHudClass;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerUIRoot> Root;

	UPROPERTY(Transient)
	TObjectPtr<UFlightHUDWidget> FlightHud;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> RevampHud;

	FDelegateHandle RevampModeChangedHandle;
};
