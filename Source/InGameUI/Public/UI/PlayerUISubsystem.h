#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PlayerUISubsystem.generated.h"

class UFlightHUDWidget;
class UHudDataSource;
class UPlayerUIRoot;

/** Owns the local player's UI root and the layers in it; the root follows the player's current controller. */
UCLASS(Config = Game)
class INGAMEUI_API UPlayerUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	void CreateRootFor(APlayerController* PlayerController);
	void RemoveRoot();

	UPROPERTY(Config)
	TSoftClassPtr<UPlayerUIRoot> RootClass;

	UPROPERTY(Config)
	TSoftClassPtr<UFlightHUDWidget> HudClass;

	/** What feeds the HUD; unset uses the PIE mock. */
	UPROPERTY(Config)
	TSoftClassPtr<UHudDataSource> DataSourceClass;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerUIRoot> Root;
};
