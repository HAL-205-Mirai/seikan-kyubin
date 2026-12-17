#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SKKBAudioSettings.generated.h"

class USoundMix;
class UWorld;

/** The saved volumes (USKKBAudioSettings::SaveSlot), in percent. */
UCLASS()
class SEIKANKYUBIN_API USKKBAudioSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	int32 MasterVolume = 100;

	UPROPERTY()
	int32 BgmVolume = 80;

	UPROPERTY()
	int32 SfxVolume = 100;
};

/**
 * The player's master, music and sound effect volumes. They are applied as overrides of one Sound Mix on the two sound
 * classes of the BGM and SFX profiles: music = master x BGM, sound effects = master x SFX.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBAudioSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the volumes. */
	static const FString SaveSlot;

	static constexpr int32 MinVolume = 0;
	static constexpr int32 MaxVolume = 100;
	static constexpr int32 DefaultMasterVolume = 100;
	static constexpr int32 DefaultBgmVolume = 80;
	static constexpr int32 DefaultSfxVolume = 100;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Applies the volumes to the audio device of the current world once per world; later changes apply by themselves. */
	void EnsureApplied();

	int32 GetMasterVolume() const { return MasterVolume; }
	int32 GetBgmVolume() const { return BgmVolume; }
	int32 GetSfxVolume() const { return SfxVolume; }

	/** Each setter clamps to 0..100, applies and saves. */
	void SetMasterVolume(int32 Percent);
	void SetBgmVolume(int32 Percent);
	void SetSfxVolume(int32 Percent);

	/** The volume of a sound class: the master and the channel volume (percent) multiplied, 0..1. */
	static float ClassVolume(int32 Master, int32 Channel);

	/** Takes the values of a loaded save (null: the defaults), clamped. Public for the spec. */
	void ReadFrom(const USKKBAudioSettingsSave* Saved);

	/** Copies the volumes into Save, as the saving writes them (public for the spec, which must not touch the slot). */
	void WriteTo(USKKBAudioSettingsSave& Save) const;

private:
	void Apply();
	void SaveSettings() const;

	int32 MasterVolume = DefaultMasterVolume;
	int32 BgmVolume = DefaultBgmVolume;
	int32 SfxVolume = DefaultSfxVolume;

	/** Transient mix that only carries the two overrides; it starts at once and never ends. */
	UPROPERTY(Transient)
	TObjectPtr<USoundMix> Mix;

	/** The world whose audio device holds the pushed mix: a second push would only raise its reference count. */
	TWeakObjectPtr<UWorld> PushedWorld;

	/** Set by Initialize: only a subsystem the engine created touches the save slot (a bare object in a test does not). */
	bool bPersistent = false;
};
