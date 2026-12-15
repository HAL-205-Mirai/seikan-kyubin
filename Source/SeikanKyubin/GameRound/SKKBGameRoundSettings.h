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

	/** The opening before the countdown, while the HUD shows the shift title; no orders and no score during it. 0 skips it. */
	UPROPERTY(Config, EditAnywhere, Category = "Round", meta = (ClampMin = "0", Units = "s"))
	float IntroDurationS = 5.f;

	/**
	 * With a running view flow: game seconds from the round's end to the flow's next view (the ending), so the HUD's
	 * end card plays first. 6.4 s covers the card's start delay (1 s) and its motion (5.35 s).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Round", meta = (ClampMin = "0", Units = "s"))
	float EndingViewDelayS = 6.4f;
};
