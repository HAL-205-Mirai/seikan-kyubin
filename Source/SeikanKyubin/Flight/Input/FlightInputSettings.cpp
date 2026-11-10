#include "Flight/Input/FlightInputSettings.h"

#include "Flight/Input/FlightSettingsSave.h"
#include "HAL/PlatformMisc.h"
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
	bPersistent = true;
	const UFlightSettingsSave* Saved = UGameplayStatics::DoesSaveGameExist(SaveSlot, SaveUserIndex)
		? Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, SaveUserIndex))
		: nullptr;
	Language = Saved ? Saved->Language : FlightText::FromCulture(FPlatformMisc::GetDefaultLanguage());
}

void UFlightInputSettings::SetLanguage(EFlightLanguage NewLanguage)
{
	Language = NewLanguage;
	SaveSettings();
}

void UFlightInputSettings::WriteTo(UFlightSettingsSave& Save) const
{
	Save.SaveVersion = UFlightSettingsSave::CurrentVersion;
	Save.Language = Language;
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
