#include "Flight/Input/FlightInputSettings.h"

#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightSettingsSave.h"
#include "FlightPlayerSettings.h"
#include "Kismet/GameplayStatics.h"

const FString UFlightInputSettings::SaveSlot = TEXT("SKKBSettings");

namespace
{
	/** Single player: every save uses user index 0. */
	constexpr int32 SaveUserIndex = 0;
}

void UFlightInputSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UFlightPlayerSettings>();
	bPersistent = true;
	const UFlightSettingsSave* Saved = UGameplayStatics::DoesSaveGameExist(SaveSlot, SaveUserIndex)
		? Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, SaveUserIndex))
		: nullptr;
	ReadFrom(Saved);
	ApplyInvertPitch();
	ApplyStickSensitivity();
}

void UFlightInputSettings::ReadFrom(const UFlightSettingsSave* Saved)
{
	bInvertPitch = Saved && Saved->bInvertPitch;
	StickSensitivity = Saved ? FMath::Clamp(Saved->StickSensitivity, MinStickSensitivity, MaxStickSensitivity) : DefaultStickSensitivity;
}

float UFlightInputSettings::SteerExponentScaleFor(int32 Level)
{
	return FMath::Pow(2.f, static_cast<float>(DefaultStickSensitivity - Level) / 5.f);
}

void UFlightInputSettings::SetStickSensitivity(int32 Level)
{
	StickSensitivity = FMath::Clamp(Level, MinStickSensitivity, MaxStickSensitivity);
	ApplyStickSensitivity();
	SaveSettings();
}

void UFlightInputSettings::SetInvertPitch(bool bInvert)
{
	bInvertPitch = bInvert;
	ApplyInvertPitch();
	SaveSettings();
}

void UFlightInputSettings::WriteTo(UFlightSettingsSave& Save) const
{
	Save.SaveVersion = UFlightSettingsSave::CurrentVersion;
	Save.bInvertPitch = bInvertPitch;
	Save.StickSensitivity = StickSensitivity;
}

void UFlightInputSettings::ApplyInvertPitch() const
{
	const ULocalPlayer* Player = GetLocalPlayer();
	if (UFlightPlayerSettings* PlayerSettings = Player ? Player->GetSubsystem<UFlightPlayerSettings>() : nullptr)
	{
		// The flight plugin's normal is stick forward = nose down; this game's normal is stick forward = nose up.
		PlayerSettings->SetInvertPitch(!bInvertPitch);
	}
}

void UFlightInputSettings::ApplyStickSensitivity() const
{
	const ULocalPlayer* Player = GetLocalPlayer();
	if (UFlightPlayerSettings* PlayerSettings = Player ? Player->GetSubsystem<UFlightPlayerSettings>() : nullptr)
	{
		PlayerSettings->SetSteerExponentScale(SteerExponentScaleFor(StickSensitivity));
	}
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
