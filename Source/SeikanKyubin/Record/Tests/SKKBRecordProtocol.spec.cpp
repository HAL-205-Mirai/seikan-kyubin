#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Internationalization/Regex.h"
#include "Record/SKKBRecordProtocol.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include <limits>

BEGIN_DEFINE_SPEC(FSKKBRecordProtocolSpec, "SKKB.Record.Protocol",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBRecordProtocolSpec)

void FSKKBRecordProtocolSpec::Define()
{
	using namespace SKKBRecordProtocol;

	It("writes compact integer scores and adds venue fields only with a code", [this]()
	{
		FSKKBPlayData RecordPlay;
		RecordPlay.Score = 50;
		RecordPlay.MaxCombo = 3;
		RecordPlay.RequestId = TEXT("baec340b-dd47-44f1-9ddb-005286ecd05f");
		RecordPlay.PlayedAtUtc = FDateTime(2026, 7, 2, 12, 0, 0, 123);
		const FString RecordOnline = ScoreBody(RecordPlay);
		TestEqualSensitive(TEXT("online"), RecordOnline,
			TEXT(R"({"score":50,"max_combo":3,"duration_s":180,"request_id":"baec340b-dd47-44f1-9ddb-005286ecd05f"})"));
		RecordPlay.PlayerId = TEXT("X2A3B4");
		const FString RecordVenue = ScoreBody(RecordPlay);
		TestEqualSensitive(TEXT("venue"), RecordVenue,
			TEXT(R"({"score":50,"max_combo":3,"duration_s":180,"request_id":"baec340b-dd47-44f1-9ddb-005286ecd05f","player_id":"X2A3B4","datetime":"2026-07-02T12:00:00.123Z"})"));
		TestFalse(TEXT("no decimal suffix"), RecordOnline.Contains(TEXT(".0")) || RecordVenue.Contains(TEXT(".0")));
	});

	It("generates distinct lowercase hyphenated UUIDs", [this]()
	{
		const FRegexPattern RecordPattern(TEXT("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"));
		const FString RecordFirst = NewRequestId();
		const FString RecordSecond = NewRequestId();
		TestTrue(TEXT("first"), FRegexMatcher(RecordPattern, RecordFirst).FindNext());
		TestTrue(TEXT("second"), FRegexMatcher(RecordPattern, RecordSecond).FindNext());
		TestTrue(TEXT("different"), RecordFirst != RecordSecond);
	});

	It("floors at HUD precision and saturates to the API range", [this]()
	{
		TestEqual(TEXT("floor"), ToApiInt(1234.9), 1234);
		TestEqual(TEXT("zero"), ToApiInt(0), 0);
		TestEqual(TEXT("negative"), ToApiInt(-5), 0);
		TestEqual(TEXT("NaN"), ToApiInt(std::numeric_limits<double>::quiet_NaN()), 0);
		TestEqual(TEXT("infinity"), ToApiInt(std::numeric_limits<double>::infinity()), MAX_int32);
		TestEqual(TEXT("overflow"), ToApiInt(3.0e10), MAX_int32);
		TestEqual(TEXT("limit"), ToApiInt(2147483647.0), MAX_int32);
		TestEqual(TEXT("HUD precision"), ToApiInt(16777217.0), 16777216);
	});

	It("matches only the JSON media type regardless of case and parameters", [this]()
	{
		TestTrue(TEXT("plain"), IsJsonContentType(TEXT("application/json")));
		TestTrue(TEXT("parameters"), IsJsonContentType(TEXT("Application/JSON; charset=utf-8")));
		TestTrue(TEXT("trim"), IsJsonContentType(TEXT(" application/json ; charset=utf-8")));
		for (const TCHAR* RecordType : {TEXT("application/jsonx"), TEXT("application/problem+json"), TEXT("text/html"), TEXT("")})
		{
			TestFalse(RecordType, IsJsonContentType(RecordType));
		}
	});

	It("distinguishes API errors from blocked requests and transient failures", [this]()
	{
		using FRecordFake = FSKKBRecordFakeTransport;
		using ERecordKind = ESKKBResponseKind;
		FSKKBHttpResult RecordCreated = FRecordFake::Json(201, TEXT("{}"));
		RecordCreated.ContentType += TEXT("; charset=utf-8");
		const TPair<FSKKBHttpResult, ERecordKind> RecordCases[] = {
			{FRecordFake::Html(200), ERecordKind::Transient}, {RecordCreated, ERecordKind::Success},
			{FRecordFake::Html(401), ERecordKind::ConfigError}, {FRecordFake::Html(403), ERecordKind::ConfigError},
			{FRecordFake::Json(401, {}), ERecordKind::ConfigError}, {FRecordFake::Json(403, {}), ERecordKind::ConfigError},
			{FRecordFake::Json(409, {}), ERecordKind::Rejected},
			{FRecordFake::Json(400, {}), ERecordKind::Rejected}, {FRecordFake::Json(404, {}), ERecordKind::NotFound},
			{FRecordFake::Json(408, {}), ERecordKind::Transient}, {FRecordFake::Json(413, {}), ERecordKind::Transient},
			{FRecordFake::Json(429, {}), ERecordKind::Transient}, {FRecordFake::Json(405, {}), ERecordKind::Transient},
			{FRecordFake::Html(502), ERecordKind::Transient}, {FRecordFake::Html(524), ERecordKind::Transient},
			{FRecordFake::Html(530), ERecordKind::Transient}, {FRecordFake::Json(503, {}), ERecordKind::Transient},
			{FRecordFake::NoConnection(), ERecordKind::Transient}, {FRecordFake::TimedOut(), ERecordKind::Transient},
			{FRecordFake::Html(302), ERecordKind::Transient}
		};
		for (const auto& RecordCase : RecordCases)
		{
			TestTrue(FString::Printf(TEXT("%d %s"), RecordCase.Key.Status, *RecordCase.Key.ContentType),
				Classify(RecordCase.Key) == RecordCase.Value);
		}
		RecordCreated.bTimedOut = true;
		TestTrue(TEXT("timeout wins"), Classify(RecordCreated) == ERecordKind::Transient);
	});

	It("reads the documented score and accepts server codes starting with a digit", [this]()
	{
		FSKKBScoreResponse RecordResponse;
		TestTrue(TEXT("example"), ParseScoreResponse(
			TEXT(R"({"player_id":"X2A3B4","datetime":"2026-07-02T12:00:00.123456Z","rank":2,"total":3})"), RecordResponse));
		TestEqualSensitive(TEXT("code"), RecordResponse.PlayerId, TEXT("X2A3B4"));
		TestEqual(TEXT("rank"), RecordResponse.Rank, 2);
		TestEqual(TEXT("total"), RecordResponse.Total, 3);
		TestEqualSensitive(TEXT("datetime"), RecordResponse.PlayedAt, TEXT("2026-07-02T12:00:00.123456Z"));
		TestTrue(TEXT("digit"), ParseScoreResponse(TEXT(R"({"player_id":"4K7M2P","rank":2,"total":3})"), RecordResponse));
		TestEqualSensitive(TEXT("digit code"), RecordResponse.PlayerId, TEXT("4K7M2P"));
		TestTrue(TEXT("optional date cleared"), RecordResponse.PlayedAt.IsEmpty());
	});

	It("rejects portal responses and malformed or coerced score fields", [this]()
	{
		FSKKBScoreResponse RecordResponse;
		for (const TCHAR* RecordBody : {
			TEXT(R"({"rank":2,"total":3})"), TEXT(R"({"player_id":"","rank":2,"total":3})"),
			TEXT(R"({"player_id":4,"rank":2,"total":3})"), TEXT(R"({"player_id":"X","rank":"2","total":3})"),
			TEXT(R"({"player_id":"X","rank":2.5,"total":3})"), TEXT(R"({"player_id":"X","rank":2,"total":2147483648})"),
			TEXT(R"({"player_id":"X","rank":2})"), TEXT("[]"), TEXT(R"({"portal":true})"), TEXT("<html>"),
			// Documented domain rules: a player code is six alternating letter/digit characters, rank is one-based,
			// total is the number of records, and a present datetime must parse.
			TEXT(R"({"player_id":"X2A3B4","rank":0,"total":3})"),
			TEXT(R"({"player_id":"X2A3B4","rank":4,"total":3})"),
			TEXT(R"({"player_id":" X2A3B4","rank":1,"total":1})"),
			TEXT(R"({"player_id":"x2a3b4","rank":1,"total":1})"),
			TEXT(R"({"player_id":"X2A3I4","rank":1,"total":1})"),
			TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":"not-a-date"})"),
			TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":5})"),
			// The documented UTC ISO 8601 response form: a date-only value and a suffix after Z are invalid.
			TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":"2026-07-02"})"),
			TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":"2026-07-02T12:00:00Zjunk"})")})
		{
			TestFalse(RecordBody, ParseScoreResponse(RecordBody, RecordResponse));
		}
	});

	It("requires an array of complete rankings and preserves the server datetime", [this]()
	{
		const FString RecordEntry = TEXT(R"({"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00.123456Z","rank":2})");
		TArray<FSKKBRankingEntry> RecordEntries;
		TestTrue(TEXT("example"), ParseRankings(TEXT("[") + RecordEntry + TEXT("]"), RecordEntries));
		if (TestEqual(TEXT("one"), RecordEntries.Num(), 1))
		{
			TestEqualSensitive(TEXT("code"), RecordEntries[0].PlayerId, TEXT("X2A3B4"));
			TestEqual(TEXT("score"), RecordEntries[0].Score, 50);
			TestEqual(TEXT("combo"), RecordEntries[0].MaxCombo, 3);
			TestEqual(TEXT("rank"), RecordEntries[0].Rank, 2);
			TestEqualSensitive(TEXT("datetime"), RecordEntries[0].PlayedAt, TEXT("2026-07-02T12:00:00.123456Z"));
		}
		TestTrue(TEXT("a server code can start with a digit"), ParseRankings(
			TEXT(R"([{"player_id":"4K7M2P","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00.123456Z","rank":2}])"),
			RecordEntries));
		if (TestEqual(TEXT("the digit-first entry"), RecordEntries.Num(), 1))
		{
			TestEqualSensitive(TEXT("digit-first code"), RecordEntries[0].PlayerId, TEXT("4K7M2P"));
		}
		TestTrue(TEXT("empty array"), ParseRankings(TEXT("[]"), RecordEntries));
		TestEqual(TEXT("cleared"), RecordEntries.Num(), 0);
		TestFalse(TEXT("portal"), ParseRankings(TEXT(R"({"portal":true})"), RecordEntries));
		TestFalse(TEXT("bad second entry"), ParseRankings(TEXT("[") + RecordEntry + TEXT(",{}]"), RecordEntries));
		TestTrue(TEXT("no partial list"), RecordEntries.IsEmpty());
		for (const TCHAR* RecordBody : {
			TEXT(R"([{"player_id":"X2A3B4","score":-1,"max_combo":3,"datetime":"2026-07-02T12:00:00Z","rank":2}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":-3,"datetime":"2026-07-02T12:00:00Z","rank":2}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00Z","rank":0}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"not-a-date","rank":2}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"rank":2}])"),
			TEXT(R"([{"player_id":"x2a3b4","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00Z","rank":2}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"2026-07-02","rank":2}])"),
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00Zjunk","rank":2}])")})
		{
			TestFalse(RecordBody, ParseRankings(RecordBody, RecordEntries));
		}
	});

	It("requires the whole UTC response timestamp shape in both parsers", [this]()
	{
		// Reject: text after the Z, a bare date, other date separators, a space instead of T, a numeric offset,
		// a bare dot, a tenth fractional digit, impossible values, and a present but empty field.
		const TCHAR* const RecordRejectedDatetimes[] = {
			TEXT("2026-07-02T12:00:00ZjunkZ"),
			TEXT("2026-07-02T12:00:00Zjunk"),
			TEXT("2026-07-02"),
			TEXT("2026/07/02T12:00:00Z"),
			TEXT("2026-07-02 12:00:00Z"),
			TEXT("2026-07-02T12:00:00+09:00"),
			TEXT("2026-07-02T12:00:00.Z"),
			TEXT("2026-07-02T12:00:00.1234567890Z"),
			TEXT("2026-02-30T12:00:00Z"),
			TEXT("2026-07-02T24:00:00Z"),
			TEXT("")
		};
		for (const TCHAR* RecordDatetime : RecordRejectedDatetimes)
		{
			FSKKBScoreResponse RecordResponse;
			const FString RecordScoreBody = FString::Printf(
				TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":"%s"})"), RecordDatetime);
			TestFalse(FString::Printf(TEXT("POST rejects %s"), RecordDatetime),
				ParseScoreResponse(RecordScoreBody, RecordResponse));
			TArray<FSKKBRankingEntry> RecordEntries;
			const FString RecordRankingBody = FString::Printf(
				TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"rank":1,"datetime":"%s"}])"), RecordDatetime);
			TestFalse(FString::Printf(TEXT("ranking rejects %s"), RecordDatetime),
				ParseRankings(RecordRankingBody, RecordEntries));
		}
		// Accept the documented form with zero, one, six or nine fractional digits and keep the original string.
		const TCHAR* const RecordAcceptedDatetimes[] = {
			TEXT("2026-07-02T12:00:00Z"),
			TEXT("2026-07-02T12:00:00.1Z"),
			TEXT("2026-07-02T12:00:00.123456Z"),
			TEXT("2026-07-02T12:00:00.123456789Z")
		};
		for (const TCHAR* RecordDatetime : RecordAcceptedDatetimes)
		{
			FSKKBScoreResponse RecordResponse;
			const FString RecordScoreBody = FString::Printf(
				TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1,"datetime":"%s"})"), RecordDatetime);
			if (TestTrue(FString::Printf(TEXT("POST accepts %s"), RecordDatetime),
				ParseScoreResponse(RecordScoreBody, RecordResponse)))
			{
				TestEqualSensitive(FString::Printf(TEXT("POST keeps %s"), RecordDatetime), RecordResponse.PlayedAt,
					RecordDatetime);
			}
			TArray<FSKKBRankingEntry> RecordEntries;
			const FString RecordRankingBody = FString::Printf(
				TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"rank":1,"datetime":"%s"}])"), RecordDatetime);
			if (TestTrue(FString::Printf(TEXT("ranking accepts %s"), RecordDatetime),
				ParseRankings(RecordRankingBody, RecordEntries)))
			{
				if (TestEqual(TEXT("one entry"), RecordEntries.Num(), 1))
				{
					TestEqualSensitive(FString::Printf(TEXT("ranking keeps %s"), RecordDatetime),
						RecordEntries[0].PlayedAt, RecordDatetime);
				}
			}
		}
		// A POST response may omit the datetime; a ranking entry may not.
		FSKKBScoreResponse RecordResponse;
		TestTrue(TEXT("POST without datetime"),
			ParseScoreResponse(TEXT(R"({"player_id":"X2A3B4","rank":1,"total":1})"), RecordResponse));
		TestTrue(TEXT("POST datetime stays empty"), RecordResponse.PlayedAt.IsEmpty());
		TArray<FSKKBRankingEntry> RecordEntries;
		TestFalse(TEXT("ranking without datetime"),
			ParseRankings(TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"rank":1}])"), RecordEntries));
	});

	It("extracts server errors and fills the card template", [this]()
	{
		TestEqualSensitive(TEXT("error"), ServerError(TEXT(R"({"error": "Player not found."})")), TEXT("Player not found."));
		TestTrue(TEXT("missing error"), ServerError(TEXT("{}")).IsEmpty());
		TestEqualSensitive(TEXT("card"), CardUrl(TEXT("https://play-dev.seikan-kyubin.top/{PLAY_CODE}"), TEXT("X2A3B4")),
			TEXT("https://play-dev.seikan-kyubin.top/X2A3B4"));
	});

	Describe("clock skew", [this]()
	{
		It("subtracts the server date from the local UTC and rejects other text", [this]()
		{
			const auto RecordSkew = ClockSkewSeconds(TEXT("Mon, 14 Dec 2026 13:00:00 GMT"), FDateTime(2026, 12, 14, 13, 2, 0));
			if (TestTrue(TEXT("parsed"), RecordSkew.IsSet()))
			{
				TestEqual(TEXT("two minutes"), *RecordSkew, 120.0);
			}
			TestFalse(TEXT("garbage"), ClockSkewSeconds(TEXT("not an HTTP date"), FDateTime(2026, 12, 14, 13, 2, 0)).IsSet());
			TestFalse(TEXT("empty"), ClockSkewSeconds(TEXT(""), FDateTime(2026, 12, 14, 13, 2, 0)).IsSet());
		});
	});
}

#endif
