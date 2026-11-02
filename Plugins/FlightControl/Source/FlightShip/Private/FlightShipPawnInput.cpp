#include "FlightShipPawn.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "FlightShipEvents.h"
#include "FlightShipLog.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "UserSettings/EnhancedInputUserSettings.h"

// AFlightShipPawn's player input: binding the actions, the mapping context, reading the raw input and the debug
// override the tests and PIE smokes fly with.

void AFlightShipPawn::SetDebugInputOverride(bool bEnabled, const FFlightRawInput& Input)
{
	bDebugOverride = bEnabled;
	DebugInput = Input;
}

void AFlightShipPawn::BlockInput(FName Reason, int32 Mask)
{
	// One mask per reason: blocking the same reason again replaces it.
	InputBlocks.Add(Reason, Mask);
}

void AFlightShipPawn::UnblockInput(FName Reason)
{
	if (InputBlocks.Remove(Reason) == 0)
	{
		// Usually a typo in the reason: say which unblock found nothing, once per reason per process, so an unblock that
		// runs every frame does not flood the log.
		static TSet<FName> LoggedUnblocks;
		if (!LoggedUnblocks.Contains(Reason))
		{
			LoggedUnblocks.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("UnblockInput: no input block for reason '%s'"), *Reason.ToString());
		}
	}
}

int32 AFlightShipPawn::GetBlockedInput() const
{
	int32 Union = 0;
	for (const TPair<FName, int32>& Block : InputBlocks)
	{
		Union |= Block.Value;
	}
	return Union;
}

FFlightRawInput AFlightShipPawn::ApplyInputBlocks(FFlightRawInput Raw) const
{
	const int32 Blocked = GetBlockedInput();
	if ((Blocked & static_cast<int32>(EFlightInputMask::Pitch)) != 0)
	{
		Raw.Pitch = 0.f;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::Turn)) != 0)
	{
		Raw.Turn = 0.f;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::Throttle)) != 0)
	{
		Raw.Throttle = 0.f;
		Raw.bThrustButton = false;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::Afterburner)) != 0)
	{
		Raw.bAfterburner = false;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::AutoLevel)) != 0)
	{
		// The button and the centred-stick level-off go together: a blocked auto-level holds the pitch.
		Raw.bAutoLevel = false;
		Raw.bAllowAutoLevel = false;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::FreeLook)) != 0)
	{
		Raw.bFreeLook = false;
		Raw.Look = FVector2D::ZeroVector;
		Raw.LookStick = FVector2D::ZeroVector;
	}
	if ((Blocked & static_cast<int32>(EFlightInputMask::Handbrake)) != 0)
	{
		Raw.bHandbrake = false;
	}
	return Raw;
}

void AFlightShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		if (!bWarnedNoEnhancedInput)
		{
			bWarnedNoEnhancedInput = true;
			UE_LOG(LogFlightControl, Warning, TEXT("%s: the Default Input Component Class is not Enhanced Input; the ship ignores player input. Set Project Settings > Engine > Input > Default Classes > Default Input Component Class to EnhancedInputComponent."), *GetName());
		}
		return;
	}
	if (!InputActions.IsComplete())
	{
		UE_LOG(LogFlightControl, Warning, TEXT("%s: InputActions are not all assigned (see the ship Blueprint); the ship ignores player input."), *GetName());
		return;
	}
	for (const UInputAction* Action : { InputActions.Pitch.Get(), InputActions.Turn.Get(), InputActions.Throttle.Get(),
			 InputActions.ThrustButton.Get(), InputActions.Afterburner.Get(), InputActions.Handbrake.Get(),
			 InputActions.AutoLevel.Get(), InputActions.FreeLook.Get(), InputActions.Look.Get(),
			 InputActions.LookStick.Get() })
	{
		EnhancedInput->BindActionValue(Action);
	}
}

void AFlightShipPawn::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	const APlayerController* PC = Cast<APlayerController>(Controller);
	UEnhancedInputLocalPlayerSubsystem* Subsystem = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	const UInputMappingContext* Context = InputActions.Context.Get();
	if (!Subsystem || !Context)
	{
		return;
	}
	// Registered before it is added, so saved rebinds apply from the first rebuild.
	if (UEnhancedInputUserSettings* Settings = Subsystem->GetUserSettings())
	{
		if (!Settings->IsMappingContextRegistered(Context))
		{
			Settings->RegisterInputMappingContext(Context);
		}
	}
	if (!Subsystem->HasMappingContext(Context))
	{
		Subsystem->AddMappingContext(Context, InputMappingPriority);
	}
}

FFlightRawInput AFlightShipPawn::ReadRawInput() const
{
	if (bDebugOverride)
	{
		return DebugInput;
	}
	FFlightRawInput Raw;
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !InputActions.IsComplete())
	{
		return Raw;
	}
	Raw.Pitch = EnhancedInput->GetBoundActionValue(InputActions.Pitch).Get<float>();
	Raw.Turn = EnhancedInput->GetBoundActionValue(InputActions.Turn).Get<float>();
	Raw.Throttle = EnhancedInput->GetBoundActionValue(InputActions.Throttle).Get<float>();
	Raw.bThrustButton = EnhancedInput->GetBoundActionValue(InputActions.ThrustButton).Get<bool>();
	Raw.bAfterburner = EnhancedInput->GetBoundActionValue(InputActions.Afterburner).Get<bool>();
	Raw.bHandbrake = EnhancedInput->GetBoundActionValue(InputActions.Handbrake).Get<bool>();
	Raw.bAutoLevel = EnhancedInput->GetBoundActionValue(InputActions.AutoLevel).Get<bool>();
	Raw.bFreeLook = EnhancedInput->GetBoundActionValue(InputActions.FreeLook).Get<bool>();
	Raw.Look = EnhancedInput->GetBoundActionValue(InputActions.Look).Get<FVector2D>();
	Raw.LookStick = EnhancedInput->GetBoundActionValue(InputActions.LookStick).Get<FVector2D>();
	return Raw;
}
