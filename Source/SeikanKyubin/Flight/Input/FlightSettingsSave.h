#pragma once

#include "CoreMinimal.h"
#include "Flight/UI/FlightText.h"
#include "GameFramework/SaveGame.h"
#include "FlightSettingsSave.generated.h"

/** The saved UI settings (UFlightInputSettings::SaveSlot). */
UCLASS()
class SEIKANKYUBIN_API UFlightSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Written as CurrentVersion; a save made before versions existed reads 0. */
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 SaveVersion = 0;

	UPROPERTY()
	EFlightLanguage Language = EFlightLanguage::English;
};
