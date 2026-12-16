#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SKKBRecordSettings.generated.h"

/**
 * Project Settings > Game > SKKB Record Server, saved to DefaultGame.ini. The record server reads it once at
 * startup; Secrets.ini (git-ignored) picks dev or prod and supplies the Cloudflare Access token.
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="SKKB Record Server"))
class SEIKANKYUBIN_API USKKBRecordSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USKKBRecordSettings();

	/** Ranking server for the dev environment, no trailing slash. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FString DevBaseUrl;

	/** Ranking server for the prod (venue) environment, no trailing slash. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FString ProdBaseUrl;

	/** Memorial card URL for the dev environment; {PLAY_CODE} is replaced with the player code. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FString DevCardUrlTemplate;

	/** Memorial card URL for the prod (venue) environment; {PLAY_CODE} is replaced with the player code. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FString ProdCardUrlTemplate;

	/** First letter of a locally issued venue code. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FString MachinePrefix;

	/** How often the subsystem probes the server while offline. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	float ProbeIntervalS;

	/** One probe's timeout. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	float ProbeTimeoutS;

	/** One submit attempt's timeout. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	float SubmitAttemptTimeoutS;

	/** Attempts after the first one. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	int32 SubmitRetries;

	/** Wait before each retry. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	float SubmitRetryDelayS;

	/** The whole submit, retries included, must finish within this many seconds or it goes offline. */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	float SubmitDeadlineS;

	/** The flow view whose arrival begins a round (the round hook submits when it ends). */
	UPROPERTY(Config, EditAnywhere, Category="Record")
	FName RoundViewName;
};
