#pragma once

#include "Record/SKKBRecordTransport.h"
#include "Record/SKKBRecordTypes.h"

namespace SKKBRecordProtocol
{
	FString NewRequestId();
	FString FormatPlayedAt(const FDateTime& Utc);
	int32 ToApiInt(double Value);
	FString ScoreBody(const FSKKBPlayData& Play);
	bool IsJsonContentType(const FString& ContentType);

	enum class ESKKBResponseKind : uint8 { Success, Rejected, NotFound, ConfigError, Transient };
	/** Success still requires validating the body with the endpoint's parser. */
	ESKKBResponseKind Classify(const FSKKBHttpResult& Result);

	struct FSKKBScoreResponse
	{
		FString PlayerId;
		int32 Rank = 0;
		int32 Total = 0;
		FString PlayedAt;
	};

	/** Requires a non-empty string player_id and integer rank and total. Reads datetime when present. */
	bool ParseScoreResponse(const FString& Body, FSKKBScoreResponse& Out);
	/** Requires a top-level JSON array (empty is fine) whose entries all parse. */
	bool ParseRankings(const FString& Body, TArray<FSKKBRankingEntry>& Out);
	FString ServerError(const FString& Body);
	FString CardUrl(const FString& Template, const FString& Code);
	/** Local UTC minus the server's Date header, in seconds. Empty when the header is not an HTTP date. */
	TOptional<double> ClockSkewSeconds(const FString& DateHeader, const FDateTime& LocalUtc);
}
