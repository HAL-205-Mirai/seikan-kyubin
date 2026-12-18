#include "Flight/Game/SKKBPlayerController.h"

#include "Audio/SKKBAudioSettings.h"
#include "Audio/SKKBSfx.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Flight/Game/SKKBGameState.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "GameRound/GameRoundClockComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "ViewFlowDirector.h"
#include "ViewFlowLibrary.h"

namespace
{
	/** Viewport z-order: the pause menu stays above the HUD. */
	constexpr int32 PauseMenuZOrder = 100;

	/** Enhanced Input mapping context priorities: the global (pause) context sits above the ship's. */
	namespace InputPriority
	{
		constexpr int32 Global = 1;
	}
}

bool ASKKBPlayerController::IsPauseMenuOpen() const
{
	return PauseMenu && PauseMenu->IsInViewport() && !PauseMenu->IsClosing();
}

UFlightInputSettings* ASKKBPlayerController::GetFlightInputSettings() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetSubsystem<UFlightInputSettings>() : nullptr;
}

UFlightGraphicsSettings* ASKKBPlayerController::GetFlightGraphicsSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlightGraphicsSettings>() : nullptr;
}

void ASKKBPlayerController::BeginPlay()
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
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (USKKBAudioSettings* Audio = GameInstance->GetSubsystem<USKKBAudioSettings>())
		{
			Audio->EnsureApplied();
		}
	}
	if (UFlightInputSettings* InputSettings = GetFlightInputSettings())
	{
		InputSettings->EnsureApplied();
	}
	if (!PauseAction || !GlobalContext)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: PauseAction or GlobalContext is not assigned (see BP_SKKBPlayerController); the pause menu cannot be opened."), *GetName());
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(GlobalContext, InputPriority::Global);
	}
}

void ASKKBPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// The pawn that held IA_Aim is gone with its release event, so the latch starts clear.
	bAimHeld = false;
}

void ASKKBPlayerController::OnUnPossess()
{
	// Before Super, while GetPawn() is still the ship whose view has the aim override.
	StopAim();
	Super::OnUnPossess();
}

void ASKKBPlayerController::StartAim()
{
	bAimHeld = true;
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetPawn()))
	{
		Ship->SetFOVOverride(SKKBShipReasons::Aim, AimFOVDeg);
		Ship->HoldCameraFraming(SKKBShipReasons::Aim);
		// The crosshair is the view's centre, where a launch goes: without inertia it does not swing past the aim.
		Ship->BlockCameraInertia(SKKBShipReasons::Aim);
	}
}

void ASKKBPlayerController::StopAim()
{
	if (!bAimHeld)
	{
		return;
	}
	bAimHeld = false;
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetPawn()))
	{
		Ship->ClearFOVOverride(SKKBShipReasons::Aim);
		Ship->ReleaseCameraFraming(SKKBShipReasons::Aim);
		Ship->UnblockCameraInertia(SKKBShipReasons::Aim);
	}
}

void ASKKBPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (EnhancedInput && PauseAction)
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &ASKKBPlayerController::TogglePauseMenu);
	}
	if (EnhancedInput && AimAction)
	{
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &ASKKBPlayerController::StartAim);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &ASKKBPlayerController::StopAim);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Canceled, this, &ASKKBPlayerController::StopAim);
	}
}

void ASKKBPlayerController::TogglePauseMenu()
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

bool ASKKBPlayerController::IsRoundOnScreen() const
{
	const UWorld* World = GetWorld();
	const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
	const AViewFlowDirector* Director = GameState ? GameState->GetRunningFlowDirector() : nullptr;
	if (!Director)
	{
		return true;
	}
	if (Director->IsTransitioning() || Director->GetCurrentView() != GameplayView)
	{
		return false;
	}
	const UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
	return !RoundClock || !RoundClock->HasEnded();
}

void ASKKBPlayerController::OpenPauseMenu()
{
	// The menu takes the cursor, so IA_Aim's release may never reach the action.
	StopAim();
	if (IsPauseMenuOpen())
	{
		return;
	}
	if (!PauseMenuClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: PauseMenuClass is not assigned (see BP_SKKBPlayerController); the pause menu cannot be opened."), *GetName());
		return;
	}
	if (!IsRoundOnScreen())
	{
		return;
	}
	if (!PauseMenu)
	{
		PauseMenu = CreateWidget<UPauseMenuWidget>(this, PauseMenuClass);
		if (!PauseMenu)
		{
			return;
		}
	}
	PauseMenu->OnOpened();
	// Opened again during its fade-out, the menu is still in the viewport.
	if (!PauseMenu->IsInViewport())
	{
		PauseMenu->AddToViewport(PauseMenuZOrder);
	}
	SetPause(true);
	SKKB_SFX_PLAY_UI(this, USKKBSfxProfile::Get(), Round, Pause);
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

void ASKKBPlayerController::ClosePauseMenu()
{
	if (!IsPauseMenuOpen())
	{
		return;
	}
	PauseMenu->OnClosed();
	SetPause(false);
	SKKB_SFX_PLAY_UI(this, USKKBSfxProfile::Get(), Round, Resume);
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ASKKBPlayerController::QuitRound()
{
	ClosePauseMenu();
	ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr;
	if (GameState)
	{
		GameState->ResetRound();
	}
	if (UViewFlowLibrary::GoToView(this, QuitView))
	{
		SKKBUISound::Play(this, ESKKBUISound::ViewTransition);
	}
	else if (GameState)
	{
		// ResetRound left the round waiting; without a view change nothing else starts it.
		GameState->BeginRound();
	}
}
