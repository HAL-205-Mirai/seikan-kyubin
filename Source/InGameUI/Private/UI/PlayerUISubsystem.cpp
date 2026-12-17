#include "UI/PlayerUISubsystem.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "UI/PlayerUIRoot.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogInGameUI, Log, All);

	/** Under the pause menu (100), which the player controller adds to the viewport. */
	constexpr int32 RootViewportZOrder = 5;
	constexpr int32 HudLayerZOrder = 0;
}

void UPlayerUISubsystem::Deinitialize()
{
	RemoveRoot();
	Super::Deinitialize();
}

void UPlayerUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	if (Root && Root->GetOwningPlayer() == NewPlayerController)
	{
		return;
	}
	RemoveRoot();
	if (NewPlayerController)
	{
		CreateRootFor(NewPlayerController);
	}
}

void UPlayerUISubsystem::CreateRootFor(APlayerController* PlayerController)
{
	const TSubclassOf<UPlayerUIRoot> LoadedRootClass = RootClass.LoadSynchronous();
	const TSubclassOf<UUserWidget> LoadedHudClass = HudClass.LoadSynchronous();
	if (!LoadedRootClass || !LoadedHudClass)
	{
		UE_LOG(LogInGameUI, Error, TEXT("RootClass '%s' or HudClass '%s' in [/Script/InGameUI.PlayerUISubsystem] does not load; no in-game UI is shown."),
			*RootClass.ToString(), *HudClass.ToString());
		return;
	}

	if (!PlayerController->GetLocalPlayer())
	{
		UE_LOG(LogInGameUI, Error, TEXT("No local player for %s; no in-game UI is shown."), *PlayerController->GetName());
		return;
	}

	Root = CreateWidget<UPlayerUIRoot>(PlayerController, LoadedRootClass);
	if (!Root)
	{
		UE_LOG(LogInGameUI, Error, TEXT("Failed to create UI root %s for %s."), *LoadedRootClass->GetName(), *PlayerController->GetName());
		return;
	}
	if (!Root->AddToPlayerScreen(RootViewportZOrder))
	{
		// No owning local player was checked above, so this is a missing game viewport or layer manager.
		UE_LOG(LogInGameUI, Warning, TEXT("UI root %s was not added to the player screen for %s."), *LoadedRootClass->GetName(), *PlayerController->GetName());
		RemoveRoot();
		return;
	}
	Hud = CreateWidget<UUserWidget>(PlayerController, LoadedHudClass);
	if (!Hud)
	{
		UE_LOG(LogInGameUI, Error, TEXT("Failed to create HUD %s for %s."), *LoadedHudClass->GetName(), *PlayerController->GetName());
		RemoveRoot();
		return;
	}
	Root->AddLayer(Hud, HudLayerZOrder);
	Hud->SetVisibility(ESlateVisibility::HitTestInvisible);
	UE_LOG(LogInGameUI, Log, TEXT("UI root %s with HUD %s created for %s."), *LoadedRootClass->GetName(), *LoadedHudClass->GetName(), *PlayerController->GetName());
}

void UPlayerUISubsystem::RemoveRoot()
{
	Hud = nullptr;
	if (Root)
	{
		Root->RemoveFromParent();
		Root = nullptr;
	}
}
