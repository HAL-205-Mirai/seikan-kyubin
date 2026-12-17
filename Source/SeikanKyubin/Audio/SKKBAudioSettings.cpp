#include "Audio/SKKBAudioSettings.h"

#include "Audio/SKKBBgmProfile.h"
#include "Audio/SKKBSfxProfile.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

const FString USKKBAudioSettings::SaveSlot = TEXT("SKKBAudio");

namespace
{
	/** Single player: every save uses user index 0. */
	constexpr int32 SaveUserIndex = 0;

	int32 ClampVolume(int32 Percent)
	{
		return FMath::Clamp(Percent, USKKBAudioSettings::MinVolume, USKKBAudioSettings::MaxVolume);
	}
}

void USKKBAudioSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bPersistent = true;
	const USKKBAudioSettingsSave* Saved = UGameplayStatics::DoesSaveGameExist(SaveSlot, SaveUserIndex)
		? Cast<USKKBAudioSettingsSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, SaveUserIndex))
		: nullptr;
	ReadFrom(Saved);
}

void USKKBAudioSettings::Deinitialize()
{
	// An editor session keeps its audio device between games: a mix left pushed would stack with the next game's.
	if (UWorld* World = PushedWorld.Get())
	{
		UGameplayStatics::PopSoundMixModifier(World, Mix);
	}
	Super::Deinitialize();
}

void USKKBAudioSettings::EnsureApplied()
{
	Apply();
}

void USKKBAudioSettings::SetMasterVolume(int32 Percent)
{
	MasterVolume = ClampVolume(Percent);
	Apply();
	SaveSettings();
}

void USKKBAudioSettings::SetBgmVolume(int32 Percent)
{
	BgmVolume = ClampVolume(Percent);
	Apply();
	SaveSettings();
}

void USKKBAudioSettings::SetSfxVolume(int32 Percent)
{
	SfxVolume = ClampVolume(Percent);
	Apply();
	SaveSettings();
}

float USKKBAudioSettings::ClassVolume(int32 Master, int32 Channel)
{
	return static_cast<float>(ClampVolume(Master)) / MaxVolume * static_cast<float>(ClampVolume(Channel)) / MaxVolume;
}

void USKKBAudioSettings::ReadFrom(const USKKBAudioSettingsSave* Saved)
{
	MasterVolume = Saved ? ClampVolume(Saved->MasterVolume) : DefaultMasterVolume;
	BgmVolume = Saved ? ClampVolume(Saved->BgmVolume) : DefaultBgmVolume;
	SfxVolume = Saved ? ClampVolume(Saved->SfxVolume) : DefaultSfxVolume;
}

void USKKBAudioSettings::WriteTo(USKKBAudioSettingsSave& Save) const
{
	Save.Version = USKKBAudioSettingsSave::CurrentVersion;
	Save.MasterVolume = MasterVolume;
	Save.BgmVolume = BgmVolume;
	Save.SfxVolume = SfxVolume;
}

void USKKBAudioSettings::Apply()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!Mix)
	{
		Mix = NewObject<USoundMix>(this);
		Mix->InitialDelay = 0.f;
		Mix->FadeInTime = 0.f;
		Mix->Duration = -1.f;
		Mix->FadeOutTime = 0.f;
	}
	if (PushedWorld.Get() != World)
	{
		UGameplayStatics::PushSoundMixModifier(World, Mix);
		PushedWorld = World;
	}
	// The override is replaced, not stacked: a repeated call with the same class only changes its volume.
	if (USoundClass* BgmClass = USKKBBgmProfile::Get().SoundClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(World, Mix, BgmClass, ClassVolume(MasterVolume, BgmVolume), 1.f, 0.f, true);
	}
	if (USoundClass* SfxClass = USKKBSfxProfile::Get().SoundClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(World, Mix, SfxClass, ClassVolume(MasterVolume, SfxVolume), 1.f, 0.f, true);
	}
}

void USKKBAudioSettings::SaveSettings() const
{
	if (!bPersistent)
	{
		return;
	}
	USKKBAudioSettingsSave* Save = Cast<USKKBAudioSettingsSave>(UGameplayStatics::CreateSaveGameObject(USKKBAudioSettingsSave::StaticClass()));
	WriteTo(*Save);
	// Synchronous: async saves issued in quick succession can finish out of order and leave an older state on disk.
	UGameplayStatics::SaveGameToSlot(Save, SaveSlot, SaveUserIndex);
}
