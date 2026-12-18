#pragma once

#include "CoreMinimal.h"

#include "SKKBRecordTypes.generated.h"

SEIKANKYUBIN_API DECLARE_LOG_CATEGORY_EXTERN(LogSKKBRecord, Log, All);

UENUM(BlueprintType)
enum class ESKKBRecordEnvironment : uint8 { Dev, Prod };

UENUM(BlueprintType)
enum class ESKKBPlayRecordStatus : uint8 { None, Pending, Online, Offline, Failed, Disabled };

UENUM(BlueprintType)
enum class ESKKBOnlineState : uint8 { Unknown, Online, Offline, Misconfigured, Disabled };

/** What the result screen shows for the last play. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlayRecord
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="Record") ESKKBPlayRecordStatus Status = ESKKBPlayRecordStatus::None;
	UPROPERTY(BlueprintReadOnly, Category="Record") FString PlayCode;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 Rank = 0;   // 0 = unknown (offline)
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 Total = 0;  // 0 = unknown (offline)
	UPROPERTY(BlueprintReadOnly, Category="Record") FString CardUrl;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 Score = 0;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 MaxCombo = 0;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBRankingEntry
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="Record") FString PlayerId;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 Score = 0;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 MaxCombo = 0;
	UPROPERTY(BlueprintReadOnly, Category="Record") int32 Rank = 0;
	UPROPERTY(BlueprintReadOnly, Category="Record") FString PlayedAt;  // server ISO 8601
};

struct FSKKBRecordSecrets
{
	ESKKBRecordEnvironment Environment = ESKKBRecordEnvironment::Dev;
	FString ClientId;
	FString ClientSecret;
};

struct FSKKBRecordEndpoint
{
	ESKKBRecordEnvironment Environment = ESKKBRecordEnvironment::Dev;
	FString BaseUrl;          // no trailing slash
	FString CardUrlTemplate;  // contains {PLAY_CODE}
};

/** Where a play is: "submitting" (online try, no code), "queued" (has a venue code, waits for upload),
 *  "done" (the server confirmed this code, retained until sibling cleanup completes). */
enum class ESKKBPlayState : uint8 { Submitting, Queued, Done };

/** One play: what is sent, and what the offline queue stores. */
struct FSKKBPlayData
{
	static constexpr int32 DefaultDurationS = 180;
	static constexpr bool IsValidDuration(int32 Seconds) { return Seconds >= 1 && Seconds <= 3600; }

	FString RequestId;
	ESKKBRecordEnvironment Environment = ESKKBRecordEnvironment::Dev;
	ESKKBPlayState State = ESKKBPlayState::Submitting;
	int32 Score = 0;
	int32 MaxCombo = 0;
	int32 DurationS = DefaultDurationS;
	FDateTime PlayedAtUtc;
	FDateTime CreatedUtc;
	FString PlayerId;   // empty while Submitting
	int32 Attempts = 0;
	FString LastError;  // never holds a token
};

/** "dev" / "prod": the queue directory name and the log text. */
SEIKANKYUBIN_API const TCHAR* LexToString(ESKKBRecordEnvironment Environment);
/** "submitting" / "queued" / "done": the queue file's "state". */
SEIKANKYUBIN_API const TCHAR* LexToString(ESKKBPlayState State);
