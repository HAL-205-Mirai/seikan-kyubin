#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Record/SKKBRecordClient.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "Record/Tests/SKKBRecordLogCapture.h"

BEGIN_DEFINE_SPEC(FSKKBRecordClientSpec, "SKKB.Record.Client",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FRecordFake = FSKKBRecordFakeTransport;
	TSharedPtr<FRecordFake> RecordHttp;
	TUniquePtr<FSKKBRecordClient> RecordClient;
	TArray<FSKKBPlayRecord> RecordEvents;
	TArray<ESKKBOnlineState> RecordStates;
	double RecordNow = 0;

	void TickAt(double RecordTime)
	{
		RecordNow = RecordTime;
		RecordClient->Tick();
	}

	static FSKKBHttpResult RecordSuccess(int32 RecordStatus = 201)
	{
		return FRecordFake::Json(RecordStatus,
			TEXT(R"({"player_id":"4K7M2P","datetime":"2026-07-02T12:00:00.123456Z","rank":2,"total":3})"));
	}

	bool CheckRequests(int32 RecordCount)
	{
		return TestEqual(TEXT("request count"), RecordHttp->Requests.Num(), RecordCount);
	}

	void CheckOffline()
	{
		TestTrue(TEXT("offline"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Offline);
		TestTrue(TEXT("no venue code yet"), RecordClient->GetLastRecord().PlayCode.IsEmpty());
		TestTrue(TEXT("offline state"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
	}

	void CheckConfigError(const FSKKBHttpResult& RecordResult)
	{
		const FString RecordFragment = FString::Printf(TEXT("submit status=%d Content-Type=%s"), RecordResult.Status, *RecordResult.ContentType);
		AddExpectedErrorPlain(RecordFragment, EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, RecordResult);
		TickAt(1);
		TestTrue(TEXT("blocked"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		TestTrue(TEXT("offline"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Offline);
		RecordClient->Submit(60, 4);
		CheckRequests(1);
		TestTrue(TEXT("still offline"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Offline);
		TestEqual(TEXT("new score"), RecordClient->GetLastRecord().Score, 60);
		TestEqual(TEXT("one transition"), RecordStates.Num(), 1);
		// Allow another actual POST. Only the first configuration error may log at Error.
		RecordClient->SetForceOffline(true);
		RecordClient->SetForceOffline(false);
		RecordClient->Submit(70, 5);
		if (CheckRequests(2))
		{
			RecordHttp->Complete(1, RecordResult);
		}
		TestEqual(TEXT("error"), RecordCapture.Count(ELogVerbosity::Error, *RecordFragment), 1);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, *RecordFragment), 0);
	}
END_DEFINE_SPEC(FSKKBRecordClientSpec)

void FSKKBRecordClientSpec::Define()
{
	BeforeEach([this]()
	{
		RecordNow = 0;
		RecordEvents.Reset();
		RecordStates.Reset();
		RecordHttp = MakeShared<FRecordFake>();
		FSKKBRecordClient::FConfig RecordConfig;
		RecordConfig.Endpoint.BaseUrl = TEXT("https://ranking-dev.seikan-kyubin.test");
		RecordConfig.Endpoint.CardUrlTemplate = TEXT("https://play-dev.seikan-kyubin.test/{PLAY_CODE}");
		RecordConfig.Secrets.ClientId = TEXT("dummy-id");
		RecordConfig.Secrets.ClientSecret = TEXT("dummy-secret");
		RecordConfig.SubmitAttemptTimeoutS = 10;
		RecordConfig.SubmitRetries = 2;
		RecordConfig.SubmitRetryDelayS = 1;
		RecordConfig.SubmitDeadlineS = 15;
		RecordConfig.ProbeIntervalS = 0;
		RecordConfig.ProbeTimeoutS = 5;
		FSKKBRecordClient::FClock RecordClock;
		RecordClock.NowSeconds = [this]() { return RecordNow; };
		RecordClock.UtcNow = []() { return FDateTime(2026, 7, 2, 12, 0, 0, 123); };
		RecordClient = MakeUnique<FSKKBRecordClient>(RecordConfig, RecordHttp.ToSharedRef(), RecordClock);
		RecordClient->OnRecorded = [this](const FSKKBPlayRecord& RecordValue) { RecordEvents.Add(RecordValue); };
		RecordClient->OnStateChanged = [this](ESKKBOnlineState RecordState) { RecordStates.Add(RecordState); };
	});

	AfterEach([this]()
	{
		RecordClient.Reset();
		RecordHttp.Reset();
	});

	It("posts integer durations for each preset and both API limits", [this]()
	{
		for (int32 DurationS : {1, 60, 180, 300, 3600})
		{
			const int32 Index = RecordHttp->Requests.Num();
			RecordClient->Submit(50, 3, DurationS);
			if (!CheckRequests(Index + 1)) return;
			TestTrue(TEXT("integer duration"), RecordHttp->Requests[Index].Request.Body.Contains(
				FString::Printf(TEXT("\"duration_s\":%d,"), DurationS)));
			RecordHttp->Complete(Index, RecordSuccess());
		}
	});

	It("rejects durations outside the API range before sending", [this]()
	{
		AddExpectedErrorPlain(TEXT("Rejecting invalid duration_s="), EAutomationExpectedErrorFlags::Contains, 2);
		for (int32 DurationS : {0, 3601})
		{
			RecordClient->Submit(50, 3, DurationS);
			TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		}
		CheckRequests(0);
	});

	It("posts one authenticated score and publishes the created record once", [this]()
	{
		RecordClient->Submit(50, 3);
		TestTrue(TEXT("pending"), RecordClient->IsPending());
		TestEqual(TEXT("score"), RecordClient->GetLastRecord().Score, 50);
		TestEqual(TEXT("combo"), RecordClient->GetLastRecord().MaxCombo, 3);
		if (!CheckRequests(1)) return;
		const auto& RecordRequest = RecordHttp->Requests[0].Request;
		TestEqualSensitive(TEXT("POST"), RecordRequest.Verb, TEXT("POST"));
		TestEqualSensitive(TEXT("scores"), RecordRequest.Url, TEXT("https://ranking-dev.seikan-kyubin.test/api/scores"));
		TestTrue(TEXT("client id"), RecordRequest.Headers.FindRef(TEXT("CF-Access-Client-Id")).Equals(TEXT("dummy-id")));
		TestTrue(TEXT("client secret"), RecordRequest.Headers.FindRef(TEXT("CF-Access-Client-Secret")).Equals(TEXT("dummy-secret")));
		TestEqualSensitive(TEXT("accept"), RecordRequest.Headers.FindRef(TEXT("Accept")), TEXT("application/json"));
		TestEqualSensitive(TEXT("type"), RecordRequest.Headers.FindRef(TEXT("Content-Type")), TEXT("application/json"));
		TestEqual(TEXT("headers"), RecordRequest.Headers.Num(), 4);
		TestEqual(TEXT("timeout"), RecordRequest.TimeoutS, 10.f);
		TestTrue(TEXT("score body"), RecordRequest.Body.StartsWith(TEXT(R"({"score":50,"max_combo":3,"duration_s":180,"request_id":")")));
		RecordHttp->Complete(0, RecordSuccess());
		RecordHttp->ForceComplete(0, FRecordFake::TimedOut());
		TickAt(16);
		CheckRequests(1);
		TestTrue(TEXT("online state"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestTrue(TEXT("online record"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
		if (!TestEqual(TEXT("one publication"), RecordEvents.Num(), 1)) return;
		TestEqualSensitive(TEXT("code"), RecordEvents[0].PlayCode, TEXT("4K7M2P"));
		TestEqualSensitive(TEXT("card"), RecordEvents[0].CardUrl, TEXT("https://play-dev.seikan-kyubin.test/4K7M2P"));
		TestEqual(TEXT("rank"), RecordEvents[0].Rank, 2);
		TestEqual(TEXT("total"), RecordEvents[0].Total, 3);
		TestEqual(TEXT("score"), RecordEvents[0].Score, 50);
		TestEqual(TEXT("combo"), RecordEvents[0].MaxCombo, 3);
	});

	It("accepts already registered plays without repeating the state transition", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, RecordSuccess(200));
		TestTrue(TEXT("online"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(1, RecordSuccess(200));
		TestTrue(TEXT("distinct request IDs"), RecordHttp->Requests[0].Request.Body != RecordHttp->Requests[1].Request.Body);
		TestEqual(TEXT("two publications"), RecordEvents.Num(), 2);
		TestTrue(TEXT("one transition"), RecordStates.Num() == 1 && RecordStates[0] == ESKKBOnlineState::Online);
	});

	It("retries the same request exactly at the delay boundary", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, FRecordFake::Json(503, TEXT("{}")));
		TickAt(0.99);
		CheckRequests(1);
		TickAt(1);
		if (!CheckRequests(2)) return;
		TestEqualSensitive(TEXT("same body and id"), RecordHttp->Requests[1].Request.Body, RecordHttp->Requests[0].Request.Body);
		RecordHttp->ForceComplete(0, RecordSuccess());
		TestTrue(TEXT("old attempt ignored"), RecordClient->IsPending());
	});

	It("limits the next timeout to the remaining deadline", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordNow = 8;
		RecordHttp->Complete(0, FRecordFake::Json(503, TEXT("{}")));
		TickAt(9);
		if (CheckRequests(2)) TestEqual(TEXT("remaining"), RecordHttp->Requests[1].Request.TimeoutS, 6.f);
	});

	It("does not schedule a retry at the deadline", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordNow = 14;
		RecordHttp->Complete(0, FRecordFake::TimedOut());
		CheckOffline();
		CheckRequests(1);
	});

	It("exhausts two retries and skips the next play while offline", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, FRecordFake::NoConnection());
		TickAt(1);
		RecordHttp->Complete(1, FRecordFake::TimedOut());
		TickAt(2);
		RecordHttp->Complete(2, FRecordFake::Html(502));
		TickAt(3);
		CheckRequests(3);
		CheckOffline();
		RecordClient->Submit(60, 4);
		CheckRequests(3);
		CheckOffline();
		TestEqual(TEXT("updated score"), RecordClient->GetLastRecord().Score, 60);
		TestEqual(TEXT("no repeated state"), RecordStates.Num(), 1);
	});

	It("cancels at the deadline and ignores late success and rejections", [this]()
	{
		RecordClient->Submit(50, 3);
		TickAt(14.99);
		TestTrue(TEXT("pending"), RecordClient->IsPending());
		TestTrue(TEXT("still live"), RecordHttp->CancelledHandles.IsEmpty());
		TickAt(15);
		TestTrue(TEXT("cancelled"), RecordHttp->CancelledHandles.Contains(RecordHttp->Requests[0].Handle));
		CheckOffline();
		FSKKBRecordLogCapture RecordCapture;
		// Every late result is ignored: the deadline tick removed the handle from the in-flight map, so neither
		// a success nor a definitive rejection can reach the state machine after the fallback was published.
		for (const FSKKBHttpResult& RecordLate : {RecordSuccess(),
			FRecordFake::Json(400, TEXT(R"({"error":"late rejection"})")),
			FRecordFake::Json(409, TEXT(R"({"error":"late rejection"})"))})
		{
			RecordHttp->ForceComplete(0, RecordLate);
			CheckOffline();
			TestEqual(TEXT("one publication"), RecordEvents.Num(), 1);
		}
		TestEqual(TEXT("no rejection log"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Score rejected")), 0);
		TestEqual(TEXT("no rejection warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Score rejected")), 0);
	});

	It("accepts a parsed success that arrives exactly at the deadline", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordNow = 15;
		RecordHttp->Complete(0, RecordSuccess());
		TestTrue(TEXT("online"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
		TestEqualSensitive(TEXT("code"), RecordClient->GetLastRecord().PlayCode, TEXT("4K7M2P"));
		TestTrue(TEXT("online state"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestEqual(TEXT("one publication"), RecordEvents.Num(), 1);
	});

	It("retries a rate-limited JSON error instead of dropping the play", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, FRecordFake::Json(429, TEXT(R"({"error":"slow down"})")));
		TickAt(1);
		if (!CheckRequests(2)) return;
		TestTrue(TEXT("still pending"), RecordClient->IsPending());
		TestTrue(TEXT("no publication"), RecordEvents.IsEmpty());
		TestTrue(TEXT("not failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Pending);
	});

	It("logs a rejected request ID and server error once without retrying", [this]()
	{
		RecordClient->Submit(50, 3);
		const FString RecordId = RecordHttp->Requests[0].Request.Body.Right(38).Left(36);
		AddExpectedErrorPlain(RecordId, EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(0, FRecordFake::Json(400, TEXT(R"({"error":"Invalid score."})")));
		TickAt(1);
		CheckRequests(1);
		TestTrue(TEXT("failed"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Failed);
		TestEqual(TEXT("error"), RecordCapture.Count(ELogVerbosity::Error, *RecordId), 1);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, *RecordId), 0);
		TestEqual(TEXT("reason"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Invalid score.")), 1);
	});

	It("blocks subsequent writes on an HTML authentication error", [this]()
	{
		CheckConfigError(FRecordFake::Html(401));
	});

	It("redacts credentials echoed by a rejected score", [this]()
	{
		AddExpectedErrorPlain(TEXT("Score rejected request_id="), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, FRecordFake::Json(400, TEXT(R"({"error":"echo dummy-secret"})")));
		TestEqual(TEXT("error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Score rejected request_id=")), 1);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Score rejected request_id=")), 0);
		TestEqual(TEXT("redacted"), RecordCapture.Count(ELogVerbosity::Error, TEXT("[redacted]")), 1);
		TestEqual(TEXT("no echo"), RecordCapture.Count(ELogVerbosity::Error, TEXT("dummy-")), 0);
	});

	It("treats a missing POST route as a configuration error", [this]()
	{
		CheckConfigError(FRecordFake::Json(404, TEXT("{}")));
	});

	It("retries HTML, portal JSON and a created response without a code", [this]()
	{
		for (const auto& RecordResult : {FRecordFake::Html(200), FRecordFake::Json(200, TEXT(R"({"portal":true})")),
			FRecordFake::Json(201, TEXT(R"({"rank":2,"total":3})"))})
		{
			RecordClient->Submit(50, 3);
			const int32 RecordIndex = RecordHttp->Requests.Num() - 1;
			RecordHttp->Complete(RecordIndex, RecordResult);
			TickAt(RecordNow + 1);
			CheckRequests(RecordIndex + 2);
			TestTrue(TEXT("pending"), RecordClient->IsPending());
		}
		TestTrue(TEXT("no publication"), RecordEvents.IsEmpty());
	});

	It("forces offline immediately and cancels an active submit", [this]()
	{
		RecordClient->SetForceOffline(true);
		RecordClient->Submit(50, 3);
		CheckRequests(0);
		CheckOffline();
		RecordClient->SetForceOffline(false);
		TestTrue(TEXT("unknown"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
		RecordClient->Submit(60, 4);
		RecordClient->SetForceOffline(true);
		TestTrue(TEXT("forced"), RecordClient->IsForceOffline());
		TestTrue(TEXT("cancelled"), RecordHttp->CancelledHandles.Contains(RecordHttp->Requests[0].Handle));
		RecordHttp->ForceComplete(0, RecordSuccess());
		CheckOffline();
		TestEqual(TEXT("both published"), RecordEvents.Num(), 2);
	});

	It("keeps a new pending display independent of the previous play", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordClient->BeginPending();
		RecordHttp->Complete(0, RecordSuccess());
		TestTrue(TEXT("pending"), RecordClient->IsPending());
		TestTrue(TEXT("pending record"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Pending);
		TestTrue(TEXT("no publication"), RecordEvents.IsEmpty());
		RecordClient->ClearLastRecord();
		TestTrue(TEXT("cleared"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::None);
	});

	It("does not restore a cleared display on late success", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordClient->ClearLastRecord();
		RecordHttp->Complete(0, RecordSuccess());
		TestTrue(TEXT("cleared"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::None);
		TestTrue(TEXT("no publication"), RecordEvents.IsEmpty());
	});

	It("supersedes a submit without going offline or publishing the old play", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordClient->Submit(60, 4);
		if (!CheckRequests(2)) return;
		TestTrue(TEXT("cancelled"), RecordHttp->CancelledHandles.Contains(RecordHttp->Requests[0].Handle));
		RecordHttp->ForceComplete(0, RecordSuccess());
		TestTrue(TEXT("unknown"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
		TestTrue(TEXT("no transitions"), RecordStates.IsEmpty());
		RecordHttp->Complete(1, RecordSuccess());
		TestTrue(TEXT("online"), RecordClient->GetLastRecord().Status == ESKKBPlayRecordStatus::Online);
		if (TestEqual(TEXT("one publication"), RecordEvents.Num(), 1)) TestEqual(TEXT("second score"), RecordEvents[0].Score, 60);
	});

	It("supersedes a scheduled retry", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordHttp->Complete(0, FRecordFake::NoConnection());
		RecordClient->Submit(60, 4);
		TickAt(1);
		CheckRequests(2);
		TestTrue(TEXT("no publication"), RecordEvents.IsEmpty());
	});

	It("fetches rankings and fails closed on portal responses", [this]()
	{
		int32 RecordCalls = 0;
		auto RecordLoaded = [this, &RecordCalls](bool bRecordOk, const TArray<FSKKBRankingEntry>& RecordEntries)
		{
			TestEqual(TEXT("success"), bRecordOk, RecordCalls == 0);
			TestEqual(TEXT("entries"), RecordEntries.Num(), RecordCalls == 0 ? 1 : 0);
			++RecordCalls;
		};
		RecordClient->GetRankings(1, 1, RecordLoaded);
		if (!CheckRequests(1)) return;
		const auto& RecordRequest = RecordHttp->Requests[0].Request;
		TestEqualSensitive(TEXT("verb"), RecordRequest.Verb, TEXT("GET"));
		TestEqualSensitive(TEXT("url"), RecordRequest.Url, TEXT("https://ranking-dev.seikan-kyubin.test/api/rankings?offset=1&count=1"));
		TestEqual(TEXT("probe timeout"), RecordRequest.TimeoutS, 5.f);
		TestEqual(TEXT("headers"), RecordRequest.Headers.Num(), 3);
		RecordHttp->Complete(0, FRecordFake::Json(200,
			TEXT(R"([{"player_id":"X2A3B4","score":50,"max_combo":3,"datetime":"2026-07-02T12:00:00.123456Z","rank":2}])")));
		RecordClient->GetRankings(1, 1, RecordLoaded);
		RecordHttp->Complete(1, FRecordFake::Html(200));
		RecordClient->GetRankings(1, 1, RecordLoaded);
		RecordHttp->Complete(2, FRecordFake::Json(200, TEXT(R"({"portal":true})")));
		TestEqual(TEXT("callbacks"), RecordCalls, 3);
	});

	It("cancels every outstanding request on destruction", [this]()
	{
		RecordClient->Submit(50, 3);
		RecordClient->GetRankings(1, 1, [](bool, const TArray<FSKKBRankingEntry>&) {});
		RecordClient.Reset();
		TestEqual(TEXT("both cancelled"), RecordHttp->CancelledHandles.Num(), 2);
		for (const auto& RecordSent : RecordHttp->Requests)
		{
			TestTrue(TEXT("handle cancelled"), RecordHttp->CancelledHandles.Contains(RecordSent.Handle));
		}
	});
}

#endif
