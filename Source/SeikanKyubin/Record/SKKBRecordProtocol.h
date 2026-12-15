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

	/** Requires the documented player code, rank >= 1, total >= rank and, when present, an ISO 8601 datetime.
	 *  The POST response's datetime stays optional; when the field is present it must be a valid timestamp in
	 *  the server's exact UTC shape YYYY-MM-DDTHH:MM:SS with optional 1-9 fraction digits, ending in Z (an
	 *  empty string is rejected). */
	bool ParseScoreResponse(const FString& Body, FSKKBScoreResponse& Out);
	/** Requires a top-level JSON array (empty is fine) whose entries all parse: a documented player code, a
	 *  non-negative score and max_combo, rank >= 1 and a UTC datetime in the server's exact shape
	 *  YYYY-MM-DDTHH:MM:SS with optional 1-9 fraction digits, ending in Z. */
	bool ParseRankings(const FString& Body, TArray<FSKKBRankingEntry>& Out);
	FString ServerError(const FString& Body);
	FString CardUrl(const FString& Template, const FString& Code);
	/** Local UTC minus the server's Date header, in seconds. Empty when the header is not an HTTP date. */
	TOptional<double> ClockSkewSeconds(const FString& DateHeader, const FDateTime& LocalUtc);
}
