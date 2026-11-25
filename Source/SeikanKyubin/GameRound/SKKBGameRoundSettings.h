#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SKKBGameRoundSettings.generated.h"

/**
 * Project Settings > Game > SKKB Game Round, saved to DefaultGame.ini. The console variable skkb.Round.Enabled
 * overrides bRoundEnabled for one session. Both are read once, when a round starts.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "SKKB Game Round"))
class SEIKANKYUBIN_API USKKBGameRoundSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USKKBGameRoundSettings();

	/** Off: the round has no countdown and the HUD holds the full time. */
	UPROPERTY(Config, EditAnywhere, Category = "Round")
	bool bRoundEnabled = false;

	/** The design target is 180 s; 60 s while the round is in development. */
	UPROPERTY(Config, EditAnywhere, Category = "Round", meta = (ClampMin = "1", Units = "s"))
	float RoundDurationS = 60.f;
};
