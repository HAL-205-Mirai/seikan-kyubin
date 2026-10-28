#include "Flight/Ship/ShipPawn.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Delivery/DeliveryPrototype.h"
#include "Kismet/GameplayStatics.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "UserSettings/EnhancedInputUserSettings.h"

// AShipPawn's player input: binding the actions, the active mode's mapping context, reading each mode's raw input,
// and the debug overrides the tests and PIE smokes fly with.

void AShipPawn::SetDebugInputOverride(bool bEnabled, const FShipRawInput& Input)
{
	bDebugOverride = bEnabled;
	DebugInput = Input;
}

void AShipPawn::SetJetDebugInputOverride(bool bEnabled, const FJetRawInput& Input)
{
	bJetDebugOverride = bEnabled;
	JetDebugInput = Input;
}

void AShipPawn::SetDriveDebugInputOverride(bool bEnabled, const FDriveRawInput& Input)
{
	bDriveDebugOverride = bEnabled;
	DriveDebugInput = Input;
}

void AShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AShipPawn::WarpButtonPressed);
    PlayerInputComponent->BindKey(EKeys::SpaceBar,IE_Released,this,&AShipPawn::WarpButtonReleased);
    PlayerInputComponent->BindKey(EKeys::Z,IE_Pressed,this,&AShipPawn::EmergencyPressed);
    PlayerInputComponent->BindKey(EKeys::Z,IE_Released,this,&AShipPawn::EmergencyReleased);
    PlayerInputComponent->BindKey(EKeys::Q,IE_Pressed,this,&AShipPawn::ToggleNavigation);
    PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom,IE_Pressed,this,&AShipPawn::FireForwardCargo);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Up,IE_Pressed,this,&AShipPawn::SelectConstantCargo);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Down,IE_Pressed,this,&AShipPawn::SelectAcceleratingCargo);
    PlayerInputComponent->BindKey(EKeys::V,IE_Pressed,this,&AShipPawn::FireForwardCargo);
    PlayerInputComponent->BindKey(EKeys::One,IE_Pressed,this,&AShipPawn::SelectConstantCargo);
    PlayerInputComponent->BindKey(EKeys::Two,IE_Pressed,this,&AShipPawn::SelectAcceleratingCargo);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		return;
	}
	if (InputActions.IsComplete())
	{
		for (const UInputAction* Action : { InputActions.Translate.Get(), InputActions.Look.Get(), InputActions.LookMouse.Get(),
				 InputActions.ThrustUp.Get(), InputActions.ThrustDown.Get(), InputActions.AutoLevel.Get(), InputActions.Brake.Get(),
				 InputActions.Respawn.Get() })
		{
			EnhancedInput->BindActionValue(Action);
		}
		EnhancedInput->BindAction(InputActions.ToggleGravity, ETriggerEvent::Started, this, &AShipPawn::ToggleGravity);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: InputActions are not all assigned (see BP_Ship); the ship ignores player input."), *GetName());
	}
	if (JetInputActions.IsComplete())
	{
		for (const UInputAction* Action : { JetInputActions.Pitch.Get(), JetInputActions.Roll.Get(), JetInputActions.Yaw.Get(),
				 JetInputActions.Throttle.Get(), JetInputActions.Afterburner.Get(), JetInputActions.FreeLook.Get(),
				 JetInputActions.Look.Get(), JetInputActions.LookStick.Get() })
		{
			EnhancedInput->BindActionValue(Action);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: JetInputActions are not all assigned (see BP_Ship); Jet mode ignores player input."), *GetName());
	}
	if (DriveInputActions.IsComplete())
	{
		EnhancedInput->BindActionValue(DriveInputActions.Move);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: DriveInputActions are not all assigned (see BP_Ship); Drive mode ignores player input."), *GetName());
	}
}

void AShipPawn::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	ApplyMappingContexts();
}

void AShipPawn::ApplyMappingContexts()
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	UEnhancedInputLocalPlayerSubsystem* Subsystem = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Subsystem)
	{
		return;
	}
	const UInputMappingContext* Contexts[] = { InputActions.Context.Get(), JetInputActions.Context.Get(), DriveInputActions.Context.Get() };
	// Registered before any is added, so saved rebinds apply from the first rebuild and every mode's keys can be
	// rebound from the pause menu whichever mode is active.
	if (UEnhancedInputUserSettings* Settings = Subsystem->GetUserSettings())
	{
		for (const UInputMappingContext* Context : Contexts)
		{
			if (Context && !Settings->IsMappingContextRegistered(Context))
			{
				Settings->RegisterInputMappingContext(Context);
			}
		}
	}
	const UInputMappingContext* Active = ControlMode == EShipControlMode::Jet ? JetInputActions.Context.Get()
		: ControlMode == EShipControlMode::Drive ? DriveInputActions.Context.Get()
		: InputActions.Context.Get();
	for (const UInputMappingContext* Context : Contexts)
	{
		if (Context && Context != Active)
		{
			Subsystem->RemoveMappingContext(Context);
		}
	}
	if (Active && !Subsystem->HasMappingContext(Active))
	{
		Subsystem->AddMappingContext(Active, InputPriority::ShipMode);
	}
}

FShipRawInput AShipPawn::ReadRawInput() const
{
	if (bDebugOverride)
	{
		return DebugInput;
	}
	FShipRawInput Raw;
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !InputActions.IsComplete())
	{
		return Raw;
	}
	Raw.Translate = EnhancedInput->GetBoundActionValue(InputActions.Translate).Get<FVector2D>();
	Raw.Look = EnhancedInput->GetBoundActionValue(InputActions.Look).Get<FVector2D>();
	Raw.LookMouse = EnhancedInput->GetBoundActionValue(InputActions.LookMouse).Get<FVector2D>();
	Raw.ThrustUp = EnhancedInput->GetBoundActionValue(InputActions.ThrustUp).Get<float>();
    const APlayerController* PC=Cast<APlayerController>(Controller);
    if (bWarpButtonHeld || (PC && PC->IsInputKeyDown(EKeys::SpaceBar))) Raw.ThrustUp=0;
	Raw.ThrustDown = EnhancedInput->GetBoundActionValue(InputActions.ThrustDown).Get<float>();
	Raw.bAutoLevel = EnhancedInput->GetBoundActionValue(InputActions.AutoLevel).Get<bool>();
	Raw.bBrake = EnhancedInput->GetBoundActionValue(InputActions.Brake).Get<bool>();
    if (bDeliveryAimInputCaptured) Raw.ThrustDown=0;
	return Raw;
}

FJetRawInput AShipPawn::ReadJetRawInput() const
{
	if (bJetDebugOverride)
	{
		return JetDebugInput;
	}
	FJetRawInput Raw;
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !JetInputActions.IsComplete())
	{
		return Raw;
	}
	Raw.Pitch = EnhancedInput->GetBoundActionValue(JetInputActions.Pitch).Get<float>();
	Raw.Roll = EnhancedInput->GetBoundActionValue(JetInputActions.Roll).Get<float>();
	Raw.Yaw = EnhancedInput->GetBoundActionValue(JetInputActions.Yaw).Get<float>();
    if (const APlayerController* NavPC=Cast<APlayerController>(Controller)) if (NavPC->IsInputKeyDown(EKeys::Q)) Raw.Yaw=0;
	Raw.Throttle = EnhancedInput->GetBoundActionValue(JetInputActions.Throttle).Get<float>();
	Raw.bAfterburner = EnhancedInput->GetBoundActionValue(JetInputActions.Afterburner).Get<bool>();
    const APlayerController* PC=Cast<APlayerController>(Controller);
    if (bWarpButtonHeld || bWarpRequested || (PC && PC->IsInputKeyDown(EKeys::SpaceBar))) Raw.bAfterburner=false;
	Raw.bFreeLook = EnhancedInput->GetBoundActionValue(JetInputActions.FreeLook).Get<bool>();
	Raw.Look = EnhancedInput->GetBoundActionValue(JetInputActions.Look).Get<FVector2D>();
	Raw.LookStick = EnhancedInput->GetBoundActionValue(JetInputActions.LookStick).Get<FVector2D>();
	if (bDeliveryAimInputCaptured) { Raw.bAfterburner=false; Raw.bFreeLook=false; Raw.Throttle=FMath::Max(0.0f,Raw.Throttle); }
	// Auto-level is the shared IA_AutoLevel, mapped in IMC_Jet too.
	Raw.bAutoLevel = InputActions.AutoLevel && EnhancedInput->GetBoundActionValue(InputActions.AutoLevel).Get<bool>();
	return Raw;
}

FDriveRawInput AShipPawn::ReadDriveRawInput() const
{
	if (bDriveDebugOverride)
	{
		return DriveDebugInput;
	}
    FDriveRawInput Raw;
    const APlayerController* PadPC=Cast<APlayerController>(Controller);
    const ULocalPlayer* PadLocal=PadPC ? PadPC->GetLocalPlayer() : nullptr;
    const UFlightInputSettings* PadSettings=PadLocal ? PadLocal->GetSubsystem<UFlightInputSettings>() : nullptr;
    if (PadPC && PadSettings && PadSettings->GetActiveDevice()==EBindingDevice::Gamepad) {
        Raw.bArcadeGamepad=true;
        Raw.Move=FVector2D(PadPC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
        Raw.Look=FVector2D(PadPC->GetInputAnalogKeyState(EKeys::Gamepad_RightX),PadPC->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
        Raw.Throttle=FMath::Clamp(PadPC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis),0.0f,1.0f);
        return Raw;
    }
    const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !DriveInputActions.IsComplete() || !InputActions.IsComplete() || !JetInputActions.IsComplete())
	{
		return Raw;
	}
	Raw.Move = EnhancedInput->GetBoundActionValue(DriveInputActions.Move).Get<FVector2D>();
	// The look, throttle and afterburner actions are the other modes', mapped in IMC_Drive too.
	Raw.Look = EnhancedInput->GetBoundActionValue(InputActions.Look).Get<FVector2D>();
	Raw.LookMouse = EnhancedInput->GetBoundActionValue(InputActions.LookMouse).Get<FVector2D>();
	Raw.Throttle = EnhancedInput->GetBoundActionValue(JetInputActions.Throttle).Get<float>();
	Raw.bAfterburner = EnhancedInput->GetBoundActionValue(JetInputActions.Afterburner).Get<bool>();
    const APlayerController* PC=Cast<APlayerController>(Controller);
    if (bWarpButtonHeld || bWarpRequested || (PC && PC->IsInputKeyDown(EKeys::SpaceBar))) Raw.bAfterburner=false;
    if (bDeliveryAimInputCaptured) { Raw.bAfterburner=false; Raw.Throttle=FMath::Max(0.0f,Raw.Throttle); }
	return Raw;
}

bool AShipPawn::IsRespawnKeyHeld() const
{
    if (ControlMode==EShipControlMode::Drive && ReadDriveRawInput().bArcadeGamepad) return false;
	const UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	return EnhancedInput && InputActions.Respawn && EnhancedInput->GetBoundActionValue(InputActions.Respawn).Get<bool>();
}

void AShipPawn::FireForwardCargo() {
    if (ControlMode!=EShipControlMode::Drive) return;
    if (auto* D=Cast<ADeliveryPrototype>(UGameplayStatics::GetActorOfClass(this,ADeliveryPrototype::StaticClass()))) D->FireForwardCargo();
}
void AShipPawn::SelectConstantCargo() {
    if (ControlMode!=EShipControlMode::Drive) return;
    if (auto* D=Cast<ADeliveryPrototype>(UGameplayStatics::GetActorOfClass(this,ADeliveryPrototype::StaticClass()))) D->SelectForwardCargoMode(0);
}
void AShipPawn::SelectAcceleratingCargo() {
    if (ControlMode!=EShipControlMode::Drive) return;
    if (auto* D=Cast<ADeliveryPrototype>(UGameplayStatics::GetActorOfClass(this,ADeliveryPrototype::StaticClass()))) D->SelectForwardCargoMode(1);
}
