#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FlightSettingsSave.generated.h"

/** The saved UI settings (UFlightInputSettings::SaveSlot). */
UCLASS()
class SEIKANKYUBIN_API UFlightSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Written as CurrentVersion; a save made before versions existed reads 0. */
	static constexpr int32 CurrentVersion = 3;

	UPROPERTY()
	int32 SaveVersion = 0;

	UPROPERTY()
	bool bInvertPitch = false;

	/** A save older than version 3 has no such tag and keeps the default. */
	UPROPERTY()
	int32 StickSensitivity = 5;
};
