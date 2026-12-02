#include "Flight/Game/SKKBPlayerController.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/DeliveryHudBanner.h"
#include "Delivery/Presentation/DeliveryHudObjective.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/SKKBScoreHud.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoTargetingComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"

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

ASKKBPlayerController::ASKKBPlayerController()
{
	PauseMenuClass = UPauseMenuWidget::StaticClass();
}

bool ASKKBPlayerController::IsPauseMenuOpen() const
{
	return PauseMenu && PauseMenu->IsInViewport();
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
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (UDeliveryEventsComponent* Events = GameState ? GameState->FindComponentByClass<UDeliveryEventsComponent>() : nullptr)
	{
		DeliveryEvents = Events;
		DeliveryFactHandle = Events->OnFact.AddUObject(this, &ASKKBPlayerController::HandleDeliveryFact);
	}
	if (UFlightGraphicsSettings* Graphics = GetFlightGraphicsSettings())
	{
		Graphics->EnsureApplied();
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

void ASKKBPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* Events = DeliveryEvents.Get())
	{
		Events->OnFact.Remove(DeliveryFactHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ASKKBPlayerController::HandleDeliveryFact(const FDeliveryFact& Fact)
{
	if (const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(Fact, GetPawn()))
	{
		PendingHudBanners.Add(*Banner);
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

namespace SKKBPlayerControllerHud
{
	/** The rule of the cargo Ship carries, as the HUD bar shows it; inactive without one. */
	FHudSpeedRequirement SpeedRequirementOf(const APawn& Ship)
	{
		const ASKKBGameState* GameState = Ship.GetWorld()->GetGameState<ASKKBGameState>();
		const UOrderRuleComponent* Rules = GameState ? GameState->GetOrderRules() : nullptr;
		const UCargoRule* Carried = Rules ? Rules->FindCarriedRule(Ship) : nullptr;
		return Carried ? Carried->HudRequirement() : FHudSpeedRequirement();
	}

	/** The special objective of the order Ship carries; hidden without one. */
	FHudObjectiveText ObjectiveTextOf(const APawn& Ship)
	{
		const ASKKBGameState* GameState = Ship.GetWorld()->GetGameState<ASKKBGameState>();
		const UOrderRuleComponent* Rules = GameState ? GameState->GetOrderRules() : nullptr;
		const UDeliveryOrder* Carried = Rules ? Rules->FindCarriedOrder(Ship) : nullptr;
		return Carried ? DeliveryHudObjective::ForOrder(*Carried) : FHudObjectiveText();
	}
}

void ASKKBPlayerController::GatherHudFrame(FHudFrameInput& Out)
{
	Out.Mode = bAimHeld ? EHudMode::Aiming : EHudMode::Flight;
	Out.NewBanners = MoveTemp(PendingHudBanners);
	if (const ASKKBGameState* GameState = GetWorld()->GetGameState<ASKKBGameState>())
	{
		const UGameRoundClockComponent& RoundClock = *GameState->GetGameRoundClock();
		Out.RoundTimeLeftS = RoundClock.GetTimeLeftS();
		Out.RoundDurationS = RoundClock.GetRoundDurationS();
		Out.RoundIntroAgeS = RoundClock.GetIntroAgeS();
		Out.RoundIntroDurationS = RoundClock.GetIntroDurationS();
		Out.RoundEndAgeS = RoundClock.GetEndAgeS();
		Out.bRoundWaiting = RoundClock.IsWaitingForRound();
		Out.bRoundEndHoldsHudHidden = GameState->IsViewFlowRunning();
	}
	if (const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetPawn()))
	{
		const FFlightTelemetry Telemetry = Ship->GetTelemetry();
		Out.HeadingDeg = Telemetry.HeadingDeg;
		Out.Speed = Telemetry.SpeedMs;
		Out.ShipWorldZM = float(Ship->GetActorLocation().Z / 100.0);
	}
	if (const APawn* PlayerShip = GetPawn())
	{
		Out.SpeedRequirement = SKKBPlayerControllerHud::SpeedRequirementOf(*PlayerShip);
		Out.Objective = SKKBPlayerControllerHud::ObjectiveTextOf(*PlayerShip);
	}
	if (const ASKKBShipPawn* SKKBShip = Cast<ASKKBShipPawn>(GetPawn()))
	{
		Out.DistanceToSystemCentreM = SKKBShip->GetDistanceToSystemCentreM();
		if (USKKBScoreComponent* Score = SKKBShip->GetScoreComponent())
		{
			// The queue's single consumer: it never changes the score, which runs whether or not a HUD gathers it.
			// A ship without a score component keeps the defaults.
			SKKBScoreHud::FillFrame(*Score, Out);
		}
		if (const ACargoRing* Ring = SKKBShip->GetCargoRing())
		{
			Out.CargoCount = Ring->GetHeldCount();
			Out.CargoMax = Ring->GetCapacity();
		}
		for (const FCargoTarget& Target : SKKBShip->GetTargetingComponent()->GetTargets())
		{
			Out.Rings.Add(FHudAimRing{ Target.ScreenPos, Target.ProjectedRadiusPx, Target.AgeS });
		}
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

void ASKKBPlayerController::OpenPauseMenu()
{
	// The menu takes the cursor, so IA_Aim's release may never reach the action.
	StopAim();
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

void ASKKBPlayerController::ClosePauseMenu()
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
