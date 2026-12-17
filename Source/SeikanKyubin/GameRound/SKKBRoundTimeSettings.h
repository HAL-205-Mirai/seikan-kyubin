#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SKKBRoundTimeSettings.generated.h"

/** The saved round time (USKKBRoundTimeSettings::SaveSlot), in minutes. */
UCLASS()
class SEIKANKYUBIN_API USKKBRoundTimeSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	int32 Minutes = 3;
};

/** The round time the player chose. The round clock reads it when a round begins; a running round keeps its length. */
UCLASS()
class SEIKANKYUBIN_API USKKBRoundTimeSettings : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Save slot of the round time. */
	static const FString SaveSlot;

	/** The options of a round time row, in order. */
	static constexpr int32 MinuteOptions[] = { 1, 3, 5 };
	static constexpr int32 DefaultMinutes = 3;
	static constexpr float DefaultDurationS = DefaultMinutes * 60.f;

	/** The minutes of an option; the default for an index outside the options. */
	static int32 MinutesForIndex(int32 Index);

	/** The option of a round time; the option of the default for a value that is not offered. */
	static int32 IndexForMinutes(int32 Minutes);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	int32 GetMinutes() const { return Minutes; }
	float GetDurationS() const { return Minutes * 60.f; }

	/** Takes a value that is not offered as the default, and saves. */
	void SetMinutes(int32 InMinutes);

	/** Takes the value of a loaded save (null: the default). Public for the spec. */
	void ReadFrom(const USKKBRoundTimeSettingsSave* Saved);

	/** Copies the value into Save, as the saving writes it (public for the spec, which must not touch the slot). */
	void WriteTo(USKKBRoundTimeSettingsSave& Save) const;

private:
	void SaveSettings() const;

	int32 Minutes = DefaultMinutes;

	/** Set by Initialize: only a subsystem the engine created touches the save slot (a bare object in a test does not). */
	bool bPersistent = false;
};
