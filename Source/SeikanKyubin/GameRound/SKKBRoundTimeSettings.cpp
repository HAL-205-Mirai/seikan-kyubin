#include "GameRound/SKKBRoundTimeSettings.h"

#include "Algo/IndexOf.h"
#include "Kismet/GameplayStatics.h"

const FString USKKBRoundTimeSettings::SaveSlot = TEXT("SKKBRound");

namespace
{
	/** Single player: every save uses user index 0. */
	constexpr int32 RoundTimeSaveUserIndex = 0;
}

int32 USKKBRoundTimeSettings::MinutesForIndex(int32 Index)
{
	return Index >= 0 && Index < UE_ARRAY_COUNT(MinuteOptions) ? MinuteOptions[Index] : DefaultMinutes;
}

int32 USKKBRoundTimeSettings::IndexForMinutes(int32 Minutes)
{
	const int32 Index = Algo::IndexOf(MinuteOptions, Minutes);
	return Index != INDEX_NONE ? Index : Algo::IndexOf(MinuteOptions, DefaultMinutes);
}

void USKKBRoundTimeSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bPersistent = true;
	const USKKBRoundTimeSettingsSave* Saved = UGameplayStatics::DoesSaveGameExist(SaveSlot, RoundTimeSaveUserIndex)
		? Cast<USKKBRoundTimeSettingsSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, RoundTimeSaveUserIndex))
		: nullptr;
	ReadFrom(Saved);
}

void USKKBRoundTimeSettings::SetMinutes(int32 InMinutes)
{
	Minutes = MinutesForIndex(IndexForMinutes(InMinutes));
	SaveSettings();
}

void USKKBRoundTimeSettings::ReadFrom(const USKKBRoundTimeSettingsSave* Saved)
{
	Minutes = Saved ? MinutesForIndex(IndexForMinutes(Saved->Minutes)) : DefaultMinutes;
}

void USKKBRoundTimeSettings::WriteTo(USKKBRoundTimeSettingsSave& Save) const
{
	Save.Version = USKKBRoundTimeSettingsSave::CurrentVersion;
	Save.Minutes = Minutes;
}

void USKKBRoundTimeSettings::SaveSettings() const
{
	if (!bPersistent)
	{
		return;
	}
	USKKBRoundTimeSettingsSave* Save = Cast<USKKBRoundTimeSettingsSave>(UGameplayStatics::CreateSaveGameObject(USKKBRoundTimeSettingsSave::StaticClass()));
	WriteTo(*Save);
	// Synchronous: async saves issued in quick succession can finish out of order and leave an older state on disk.
	UGameplayStatics::SaveGameToSlot(Save, SaveSlot, RoundTimeSaveUserIndex);
}
