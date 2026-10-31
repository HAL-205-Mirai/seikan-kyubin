#include "Flight/Input/FlightInputSettings.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Flight/Control/Drive/DriveControlParams.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "Flight/Control/ShipFlightParams.h"
#include "Flight/Input/FlightSettingsSave.h"
#include "Flight/Input/InputDeviceTracker.h"
#include "GameplayTagContainer.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "UserSettings/EnhancedInputUserSettings.h"

const FString UFlightInputSettings::SaveSlot = TEXT("FCSSettings");

namespace
{
	/** Single player: every save uses user index 0. */
	constexpr int32 SaveUserIndex = 0;
}

void UFlightInputSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bPersistent = true;
	const UFlightSettingsSave* Saved = UGameplayStatics::DoesSaveGameExist(SaveSlot, SaveUserIndex)
		? Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, SaveUserIndex))
		: nullptr;
	if (Saved)
	{
		Language = Saved->Language;
		bShowKeyOverlay = Saved->bShowKeyOverlay;
		bInvertOuterWildsPitch = Saved->IsPitchInverted(EShipControlMode::OuterWilds);
		bInvertJetPitch = Saved->IsPitchInverted(EShipControlMode::Jet);
		bInvertDrivePitch = Saved->IsPitchInverted(EShipControlMode::Drive);
		bInvertFreeLook = Saved->bInvertFreeLook;
		MouseSensitivityScale = FMath::Clamp(Saved->GetMouseSensitivityScale(), MinMouseSensitivityScale, MaxMouseSensitivityScale);
	}
	else
	{
		Language = FlightText::FromCulture(FPlatformMisc::GetDefaultLanguage());
	}
}

void UFlightInputSettings::SetLanguage(EFlightLanguage NewLanguage)
{
	Language = NewLanguage;
	SaveSettings();
}

void UFlightInputSettings::SetKeyOverlayVisible(bool bVisible)
{
	bShowKeyOverlay = bVisible;
	SaveSettings();
}

bool UFlightInputSettings::IsPitchInverted(EShipControlMode Mode) const
{
	switch (Mode)
	{
	case EShipControlMode::Jet:
		return bInvertJetPitch;
	case EShipControlMode::Drive:
		return bInvertDrivePitch;
	default:
		return bInvertOuterWildsPitch;
	}
}

void UFlightInputSettings::SetPitchInverted(EShipControlMode Mode, bool bInverted)
{
	switch (Mode)
	{
	case EShipControlMode::Jet:
		bInvertJetPitch = bInverted;
		break;
	case EShipControlMode::Drive:
		bInvertDrivePitch = bInverted;
		break;
	default:
		bInvertOuterWildsPitch = bInverted;
		break;
	}
	SaveSettings();
}

void UFlightInputSettings::SetFreeLookInverted(bool bInverted)
{
	bInvertFreeLook = bInverted;
	SaveSettings();
}

float UFlightInputSettings::MouseSensitivityToSlider(float Scale)
{
	const float Clamped = FMath::Clamp(Scale, MinMouseSensitivityScale, MaxMouseSensitivityScale);
	return FMath::LogX(10.f, Clamped / MinMouseSensitivityScale) / FMath::LogX(10.f, MaxMouseSensitivityScale / MinMouseSensitivityScale);
}

float UFlightInputSettings::MouseSensitivityFromSlider(float Position)
{
	const float Decades = FMath::LogX(10.f, MaxMouseSensitivityScale / MinMouseSensitivityScale);
	return MinMouseSensitivityScale * FMath::Pow(10.f, FMath::Clamp(Position, 0.f, 1.f) * Decades);
}

void UFlightInputSettings::SetMouseSensitivityScale(float Scale, bool bSave)
{
	MouseSensitivityScale = FMath::Clamp(Scale, MinMouseSensitivityScale, MaxMouseSensitivityScale);
	if (bSave)
	{
		SaveSettings();
	}
}

void UFlightInputSettings::ApplyToTuning(FShipFlightParams& Params, FJetControlParams& JetParams, FDriveControlParams& DriveParams) const
{
	Params.bInvertPitch = Params.bInvertPitch != bInvertOuterWildsPitch;
	JetParams.bInvertPitch = JetParams.bInvertPitch != bInvertJetPitch;
	DriveParams.bInvertPitch = DriveParams.bInvertPitch != bInvertDrivePitch;
	JetParams.bInvertFreeLookPitch = JetParams.bInvertFreeLookPitch != bInvertFreeLook;
	Params.MouseSensitivity *= MouseSensitivityScale;
	JetParams.FreeLookSensitivity *= MouseSensitivityScale;
}

void UFlightInputSettings::ReportInput(FKey Key, float Amount)
{
	ActiveDevice = InputDeviceTracker::Update(ActiveDevice, Key, Amount);
}

UEnhancedInputUserSettings* UFlightInputSettings::GetUserSettings() const
{
	const ULocalPlayer* Player = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Input = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return Input ? Input->GetUserSettings() : nullptr;
}

bool UFlightInputSettings::CanRebind() const
{
	const UEnhancedInputUserSettings* Settings = GetUserSettings();
	if (!Settings)
	{
		return false;
	}
	for (const FBindingEntry& Entry : BindingCatalog::Entries())
	{
		if (Settings->FindMappingsInRow(Entry.Name).IsEmpty())
		{
			return false; // IMC_Ship / IMC_Jet / IMC_Drive not registered yet, or not named by setup_input_assets.py
		}
	}
	return true;
}

FKey UFlightInputSettings::GetKey(FName Mapping) const
{
	if (const UEnhancedInputUserSettings* Settings = GetUserSettings())
	{
		for (const FPlayerKeyMapping& KeyMapping : Settings->FindMappingsInRow(Mapping))
		{
			if (KeyMapping.GetSlot() == EPlayerMappableKeySlot::First)
			{
				return KeyMapping.GetCurrentKey();
			}
		}
	}
	const FBindingEntry* Entry = BindingCatalog::Find(Mapping);
	return Entry ? Entry->DefaultKey : EKeys::Invalid;
}

TMap<FName, FKey> UFlightInputSettings::GetCurrentKeys() const
{
	TMap<FName, FKey> Keys;
	for (const FBindingEntry& Entry : BindingCatalog::Entries())
	{
		Keys.Add(Entry.Name, GetKey(Entry.Name));
	}
	return Keys;
}

ERebindOutcome UFlightInputSettings::Rebind(FName Mapping, FKey NewKey, FName& SwappedWith)
{
	SwappedWith = NAME_None;
	UEnhancedInputUserSettings* Settings = GetUserSettings();
	if (!Settings || !CanRebind())
	{
		return ERebindOutcome::Unavailable;
	}
	const FRebindPlan Plan = KeyRebind::PlanRebind(Mapping, NewKey, GetCurrentKeys());
	for (const TPair<FName, FKey>& Change : Plan.Changes)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Change.Key;
		Args.Slot = EPlayerMappableKeySlot::First;
		Args.NewKey = Change.Value;
		FGameplayTagContainer Failure;
		Settings->MapPlayerKey(Args, Failure); // broadcasts OnSettingsChanged: the subsystem rebuilds its mappings
		if (!Failure.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not map %s to %s: %s"), *Change.Key.ToString(), *Change.Value.ToString(), *Failure.ToStringSimple());
			return ERebindOutcome::Unavailable;
		}
	}
	if (!Plan.Changes.IsEmpty())
	{
		Settings->ApplySettings();
		Settings->AsyncSaveSettings();
	}
	SwappedWith = Plan.SwappedWith;
	return Plan.Outcome;
}

void UFlightInputSettings::ResetMode(EShipControlMode Mode)
{
	UEnhancedInputUserSettings* Settings = GetUserSettings();
	if (!Settings)
	{
		return;
	}
	for (const FBindingEntry& Entry : BindingCatalog::Entries())
	{
		if (Entry.Mode != Mode)
		{
			continue;
		}
		FMapPlayerKeyArgs Args;
		Args.MappingName = Entry.Name;
		FGameplayTagContainer Failure;
		Settings->ResetAllPlayerKeysInRow(Args, Failure);
	}
	Settings->ApplySettings();
	Settings->AsyncSaveSettings();
}

TArray<FKey> UFlightInputSettings::GetLiveKeys(const UInputAction* Action) const
{
	const ULocalPlayer* Player = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Input = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return Input && Action ? Input->QueryKeysMappedToAction(Action) : TArray<FKey>();
}

void UFlightInputSettings::WriteTo(UFlightSettingsSave& Save) const
{
	Save.SaveVersion = UFlightSettingsSave::CurrentVersion;
	Save.Language = Language;
	Save.bShowKeyOverlay = bShowKeyOverlay;
	// The per-mode switches only: an older save's shared switch has been read into them.
	Save.bInvertOuterWildsPitch = bInvertOuterWildsPitch;
	Save.bInvertJetPitch = bInvertJetPitch;
	Save.bInvertDrivePitch = bInvertDrivePitch;
	Save.bInvertFreeLook = bInvertFreeLook;
	Save.MouseSensitivityScale = MouseSensitivityScale;
}

void UFlightInputSettings::SaveSettings() const
{
	if (!bPersistent)
	{
		return;
	}
	UFlightSettingsSave* Save = Cast<UFlightSettingsSave>(UGameplayStatics::CreateSaveGameObject(UFlightSettingsSave::StaticClass()));
	WriteTo(*Save);
	// Synchronous: async saves issued in quick succession can finish out of order and leave an older state on disk.
	UGameplayStatics::SaveGameToSlot(Save, SaveSlot, SaveUserIndex);
}
