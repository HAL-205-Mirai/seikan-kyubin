#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PlayerUISubsystem.generated.h"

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

private:
	void CreateRootFor(APlayerController* PlayerController);
	void RemoveRoot();

	UPROPERTY(Config)
	TSoftClassPtr<UPlayerUIRoot> RootClass;

	UPROPERTY(Config)
	TSoftClassPtr<UUserWidget> HudClass;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerUIRoot> Root;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> Hud;
};
