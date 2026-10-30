#include "Flight/Game/FCSPlayerController.h"
#include "Flight/UI/FlightPrototypeDebugWidget.h"

#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/UI/KeyOverlayWidget.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"

namespace
{
	/** Viewport z-orders: the key overlay stays under the pause menu. */
	constexpr int32 KeyOverlayZOrder = 10;
	constexpr int32 PauseMenuZOrder = 100;
}

AFCSPlayerController::AFCSPlayerController()
{
	PauseMenuClass = UPauseMenuWidget::StaticClass();
	KeyOverlayClass = UKeyOverlayWidget::StaticClass();
}

bool AFCSPlayerController::IsPauseMenuOpen() const
{
	return PauseMenu && PauseMenu->IsInViewport();
}

UFlightInputSettings* AFCSPlayerController::GetFlightInputSettings() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetSubsystem<UFlightInputSettings>() : nullptr;
}

UFlightGraphicsSettings* AFCSPlayerController::GetFlightGraphicsSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlightGraphicsSettings>() : nullptr;
}

bool AFCSPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (UFlightInputSettings* Settings = GetFlightInputSettings())
	{
		Settings->ReportInput(Params.Key, Params.AmountDepressed);
	}
	return Super::InputKey(Params);
}

void AFCSPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	if (UFlightGraphicsSettings* Graphics = GetFlightGraphicsSettings())
	{
		Graphics->EnsureApplied();
	}
	KeyOverlay = CreateWidget<UKeyOverlayWidget>(this, KeyOverlayClass ? KeyOverlayClass.Get() : UKeyOverlayWidget::StaticClass());
	if (KeyOverlay)
	{
		KeyOverlay->AddToViewport(KeyOverlayZOrder);
	}
	if (!PauseAction || !GlobalContext)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: PauseAction or GlobalContext is not assigned (see BP_FCSPlayerController); the pause menu cannot be opened."), *GetName());
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(GlobalContext, InputPriority::Global);
	}
}

void AFCSPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::F2,IE_Pressed,this,&AFCSPlayerController::TogglePrototypeDebug);
    InputComponent->BindKey(EKeys::Gamepad_RightThumbstick,IE_Pressed,this,&AFCSPlayerController::TogglePrototypeDebug);
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (EnhancedInput && PauseAction)
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AFCSPlayerController::TogglePauseMenu);
	}
}

void AFCSPlayerController::TogglePauseMenu()
{
	if (IsPauseMenuOpen())
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AFCSPlayerController::OpenPauseMenu()
{
    if (IsPrototypeDebugOpen()) TogglePrototypeDebug();
	if (IsPauseMenuOpen())
	{
		return;
	}
	if (!PauseMenu)
	{
		PauseMenu = CreateWidget<UPauseMenuWidget>(this, PauseMenuClass ? PauseMenuClass.Get() : UPauseMenuWidget::StaticClass());
		if (!PauseMenu)
		{
			return;
		}
	}
	PauseMenu->OnOpened();
	PauseMenu->AddToViewport(PauseMenuZOrder);
	SetPause(true);
	// Game and UI rather than UI only: if a click moves focus off the menu, Esc / P still reach IA_Pause,
	// which triggers while paused. Every other action stays inert because the game is paused.
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	if (UWidget* Focus = PauseMenu->GetInitialFocus())
	{
		Mode.SetWidgetToFocus(Focus->TakeWidget());
	}
	SetInputMode(Mode);
	SetShowMouseCursor(true);
}

void AFCSPlayerController::ClosePauseMenu()
{
	if (!IsPauseMenuOpen())
	{
		return;
	}
	PauseMenu->RemoveFromParent();
	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

bool AFCSPlayerController::IsPrototypeDebugOpen() const { return PrototypeDebug && PrototypeDebug->IsInViewport(); }
void AFCSPlayerController::TogglePrototypeDebug() {
    if (IsPauseMenuOpen()) return;
    if (IsPrototypeDebugOpen()) {
        PrototypeDebug->RemoveFromParent();SetInputMode(FInputModeGameOnly());SetShowMouseCursor(false);return;
    }
    if (!PrototypeDebug) PrototypeDebug=CreateWidget<UFlightPrototypeDebugWidget>(this);
    PrototypeDebug->RefreshValues();PrototypeDebug->AddToViewport(50);
    FInputModeGameAndUI Mode;Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);Mode.SetHideCursorDuringCapture(false);
    Mode.SetWidgetToFocus(PrototypeDebug->TakeWidget());SetInputMode(Mode);SetShowMouseCursor(true);
}
