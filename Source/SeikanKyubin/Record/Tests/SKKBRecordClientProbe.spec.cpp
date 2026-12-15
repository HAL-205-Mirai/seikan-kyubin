#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Record/SKKBRecordClient.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "Record/Tests/SKKBRecordLogCapture.h"

BEGIN_DEFINE_SPEC(FSKKBRecordProbeSpec, "SKKB.Record.Probe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FRecordFake = FSKKBRecordFakeTransport;
	TSharedPtr<FRecordFake> RecordHttp;
	TUniquePtr<FSKKBRecordClient> RecordClient;
	TArray<ESKKBOnlineState> RecordStates;
	double RecordNow = 0;
	FDateTime RecordUtcNow;

	void StartClient(float RecordProbeIntervalS)
	{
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
		RecordConfig.ProbeIntervalS = RecordProbeIntervalS;
		RecordConfig.ProbeTimeoutS = 5;
		FSKKBRecordClient::FClock RecordClock;
		RecordClock.NowSeconds = [this]() { return RecordNow; };
		RecordClock.UtcNow = [this]() { return RecordUtcNow; };
		RecordClient = MakeUnique<FSKKBRecordClient>(RecordConfig, RecordHttp.ToSharedRef(), RecordClock);
		RecordClient->OnStateChanged = [this](ESKKBOnlineState RecordState) { RecordStates.Add(RecordState); };
	}

	void TickAt(double RecordTime)
	{
		RecordNow = RecordTime;
		RecordClient->Tick();
	}

	static FSKKBHttpResult RecordProbeJson(const TCHAR* RecordDateHeader)
	{
		FSKKBHttpResult RecordResult = FRecordFake::Json(200, TEXT("[]"));
		RecordResult.DateHeader = RecordDateHeader;
		return RecordResult;
	}

	bool CheckRequests(int32 RecordCount)
	{
		return TestEqual(TEXT("request count"), RecordHttp->Requests.Num(), RecordCount);
	}
END_DEFINE_SPEC(FSKKBRecordProbeSpec)

void FSKKBRecordProbeSpec::Define()
{
	BeforeEach([this]()
	{
		RecordNow = 0;
		RecordUtcNow = FDateTime(2026, 7, 2, 12, 0, 0);
		RecordStates.Reset();
	});

	AfterEach([this]()
	{
		RecordClient.Reset();
		RecordHttp.Reset();
	});

	It("sends one authenticated probe on the first tick and again at the interval", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		const auto& RecordRequest = RecordHttp->Requests[0].Request;
		TestEqualSensitive(TEXT("verb"), RecordRequest.Verb, TEXT("GET"));
		TestEqualSensitive(TEXT("url"), RecordRequest.Url, TEXT("https://ranking-dev.seikan-kyubin.test/api/rankings?count=1"));
		TestTrue(TEXT("client id"), RecordRequest.Headers.FindRef(TEXT("CF-Access-Client-Id")).Equals(TEXT("dummy-id")));
		TestTrue(TEXT("client secret"), RecordRequest.Headers.FindRef(TEXT("CF-Access-Client-Secret")).Equals(TEXT("dummy-secret")));
		TestEqualSensitive(TEXT("accept"), RecordRequest.Headers.FindRef(TEXT("Accept")), TEXT("application/json"));
		TestEqual(TEXT("headers"), RecordRequest.Headers.Num(), 3);
		TestEqual(TEXT("timeout"), RecordRequest.TimeoutS, 5.f);
		RecordHttp->Complete(0, RecordProbeJson(TEXT("")));
		TickAt(29.9);
		CheckRequests(1);
		TickAt(30);
		if (CheckRequests(2))
		{
			TestEqualSensitive(TEXT("second probe"), RecordHttp->Requests[1].Request.Verb, TEXT("GET"));
		}
	});

	It("goes Online once for valid rankings", [this]()
	{
		StartClient(30);
		TickAt(0);
		RecordHttp->Complete(0, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TickAt(30);
		RecordHttp->Complete(1, RecordProbeJson(TEXT("")));
		if (TestEqual(TEXT("one transition"), RecordStates.Num(), 1))
		{
			TestTrue(TEXT("online event"), RecordStates[0] == ESKKBOnlineState::Online);
		}
	});

	It("treats an HTML body and portal JSON as offline", [this]()
	{
		StartClient(30);
		TickAt(0);
		RecordHttp->Complete(0, FRecordFake::Html(200));
		TestTrue(TEXT("html offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TickAt(30);
		RecordHttp->Complete(1, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online again"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		// The portal body must cause the Online -> Offline transition instead of inheriting an Offline state.
		TickAt(60);
		RecordHttp->Complete(2, FRecordFake::Json(200, TEXT(R"({"portal":true})")));
		TestTrue(TEXT("portal offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		if (TestEqual(TEXT("three transitions"), RecordStates.Num(), 3))
		{
			TestTrue(TEXT("offline"), RecordStates[0] == ESKKBOnlineState::Offline);
			TestTrue(TEXT("online"), RecordStates[1] == ESKKBOnlineState::Online);
			TestTrue(TEXT("offline again"), RecordStates[2] == ESKKBOnlineState::Offline);
		}
	});

	It("treats server errors and a missing connection as offline", [this]()
	{
		StartClient(30);
		TickAt(0);
		RecordHttp->Complete(0, FRecordFake::Json(503, TEXT("{}")));
		TestTrue(TEXT("503"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TickAt(30);
		RecordHttp->Complete(1, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online again"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		// Each failure below starts from Online, so it must cause its own transition.
		TickAt(60);
		RecordHttp->Complete(2, FRecordFake::Html(524));
		TestTrue(TEXT("524"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TickAt(90);
		RecordHttp->Complete(3, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online once more"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TickAt(120);
		RecordHttp->Complete(4, FRecordFake::NoConnection());
		TestTrue(TEXT("no connection"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TestEqual(TEXT("five probes"), RecordHttp->Requests.Num(), 5);
		if (TestEqual(TEXT("five transitions"), RecordStates.Num(), 5))
		{
			TestTrue(TEXT("offline"), RecordStates[0] == ESKKBOnlineState::Offline);
			TestTrue(TEXT("online"), RecordStates[1] == ESKKBOnlineState::Online);
			TestTrue(TEXT("offline"), RecordStates[2] == ESKKBOnlineState::Offline);
			TestTrue(TEXT("online"), RecordStates[3] == ESKKBOnlineState::Online);
			TestTrue(TEXT("offline"), RecordStates[4] == ESKKBOnlineState::Offline);
		}
	});

	It("recovers from a probe configuration error", [this]()
	{
		AddExpectedErrorPlain(TEXT("probe status=401 Content-Type=text/html"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		StartClient(30);
		TickAt(0);
		RecordHttp->Complete(0, FRecordFake::Html(401));
		TestTrue(TEXT("misconfigured"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		TickAt(30);
		RecordHttp->Complete(1, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online again"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TestEqual(TEXT("error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Record server configuration error: probe")), 1);
		TestEqual(TEXT("warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Record server configuration error: probe")), 0);
		TestTrue(TEXT("two transitions"), RecordStates.Num() == 2 && RecordStates[0] == ESKKBOnlineState::Misconfigured
			&& RecordStates[1] == ESKKBOnlineState::Online);
	});

	It("reports Misconfigured for a blocked write after probes and forced offline", [this]()
	{
		AddExpectedErrorPlain(TEXT("submit status=401 Content-Type=text/html"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		StartClient(30);
		RecordClient->Submit(50, 3);
		if (!CheckRequests(1)) return;
		RecordHttp->Complete(0, FRecordFake::Html(401));
		TestTrue(TEXT("misconfigured"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		TickAt(0);
		if (!CheckRequests(2)) return;
		TestEqualSensitive(TEXT("probe"), RecordHttp->Requests[1].Request.Verb, TEXT("GET"));
		RecordHttp->Complete(1, FRecordFake::Json(503, TEXT("{}")));
		TestTrue(TEXT("transient probe is offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TickAt(30);
		if (!CheckRequests(3)) return;
		RecordHttp->Complete(2, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("blocked again after offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		RecordClient->Submit(60, 4);
		CheckRequests(3);
		RecordClient->SetForceOffline(true);
		TestTrue(TEXT("forced offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		RecordClient->SetForceOffline(false);
		TestTrue(TEXT("unknown after release"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
		TickAt(30);
		if (!CheckRequests(4)) return;
		RecordHttp->Complete(3, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("blocked again after release"), RecordClient->GetOnlineState() == ESKKBOnlineState::Misconfigured);
		RecordClient->Submit(70, 5);
		CheckRequests(4);
		TestEqual(TEXT("submit error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("submit status=401")), 1);
		TestEqual(TEXT("submit warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("submit status=401")), 0);
		TestEqual(TEXT("no probe error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("probe status=")), 0);
	});

	It("records the clock skew and warns once for a large change", [this]()
	{
		AddExpectedErrorPlain(TEXT("Clock is 120 s ahead of the server"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		StartClient(30);
		TickAt(0);
		RecordHttp->Complete(0, RecordProbeJson(TEXT("Thu, 02 Jul 2026 11:58:00 GMT")));
		const auto RecordSkew = RecordClient->GetClockSkewSeconds();
		if (TestTrue(TEXT("skew set"), RecordSkew.IsSet()))
		{
			TestEqual(TEXT("120 seconds"), *RecordSkew, 120.0);
		}
		TickAt(30);
		RecordHttp->Complete(1, RecordProbeJson(TEXT("Thu, 02 Jul 2026 11:57:55 GMT")));
		const auto RecordLaterSkew = RecordClient->GetClockSkewSeconds();
		if (TestTrue(TEXT("later skew set"), RecordLaterSkew.IsSet()))
		{
			TestEqual(TEXT("125 seconds"), *RecordLaterSkew, 125.0);
		}
		TestEqual(TEXT("one warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Clock is")), 1);
		TestEqual(TEXT("warning text"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("Clock is 120 s ahead of the server")), 1);
		TestEqual(TEXT("not an error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Clock is")), 0);
	});

	It("cancels the probe when forced offline and probes again when released", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		RecordClient->SetForceOffline(true);
		TestTrue(TEXT("cancelled"), RecordHttp->CancelledHandles.Contains(RecordHttp->Requests[0].Handle));
		TestTrue(TEXT("offline"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		RecordHttp->ForceComplete(0, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("late probe ignored"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		TickAt(1);
		CheckRequests(1);
		RecordClient->SetForceOffline(false);
		TestTrue(TEXT("unknown"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
		TickAt(1);
		CheckRequests(2);
	});

	It("never probes when the interval is zero", [this]()
	{
		StartClient(0);
		TickAt(0);
		TickAt(30);
		TickAt(100);
		CheckRequests(0);
		TestTrue(TEXT("unknown"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
	});

	It("does not change the online state while a probe is outstanding", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		RecordClient->Submit(50, 3);
		if (CheckRequests(2))
		{
			TestEqualSensitive(TEXT("submit"), RecordHttp->Requests[1].Request.Verb, TEXT("POST"));
		}
		TestTrue(TEXT("unknown"), RecordClient->GetOnlineState() == ESKKBOnlineState::Unknown);
		TestTrue(TEXT("no events"), RecordStates.IsEmpty());
	});

	It("fails a rankings request fast while forced offline", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		RecordHttp->Complete(0, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		RecordClient->SetForceOffline(true);
		int32 RecordCalls = 0;
		bool bRecordSuccess = true;
		RecordClient->GetRankings(0, 1, [&RecordCalls, &bRecordSuccess](bool bRecordOk, const TArray<FSKKBRankingEntry>&)
		{
			++RecordCalls;
			bRecordSuccess = bRecordOk;
		});
		TestEqual(TEXT("the callback runs immediately"), RecordCalls, 1);
		TestFalse(TEXT("it reports failure"), bRecordSuccess);
		CheckRequests(1);
	});

	It("ignores a redundant forced-offline release", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		RecordHttp->Complete(0, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		RecordClient->SetForceOffline(false);
		TestTrue(TEXT("the state is untouched"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		TickAt(1);
		// A release that was not forced must not restart the probe interval.
		CheckRequests(1);
		TickAt(30);
		CheckRequests(2);
	});

	It("prints the full clock skew without narrowing it", [this]()
	{
		StartClient(30);
		TickAt(0);
		if (!CheckRequests(1)) return;
		FDateTime RecordServerUtc;
		if (!TestTrue(TEXT("the old HTTP date parses"),
			FDateTime::ParseHttpDate(TEXT("Mon, 01 Jan 1900 00:00:00 GMT"), RecordServerUtc)))
		{
			return;
		}
		const int64 RecordExpected = FMath::RoundToInt64(FMath::Abs((RecordUtcNow - RecordServerUtc).GetTotalSeconds()));
		TestTrue(TEXT("the skew does not fit in int32"), RecordExpected > MAX_int32);
		AddExpectedErrorPlain(TEXT("Clock is"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		RecordHttp->Complete(0, RecordProbeJson(TEXT("Mon, 01 Jan 1900 00:00:00 GMT")));
		const FString RecordFragment = FString::Printf(TEXT("Clock is %lld s ahead of the server"), RecordExpected);
		TestEqual(TEXT("the full magnitude is logged"),
			RecordCapture.Count(ELogVerbosity::Warning, *RecordFragment), 1);
		TestEqual(TEXT("not an error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("Clock is")), 0);
	});

	It("reports Disabled and no clock skew when the subsystem is disabled", [this]()
	{
		auto* RecordGameInstance = NewObject<UGameInstance>();
		auto* RecordSubsystem = NewObject<USKKBRecordSubsystem>(RecordGameInstance);
		FSKKBRecordStartup RecordStartup;
		RecordStartup.bEnabled = false;
		RecordStartup.DisabledReason = TEXT("disabled for the test");
		RecordSubsystem->StartForTest(RecordStartup, []() -> TSharedRef<ISKKBRecordTransport>
		{
			return MakeShared<FRecordFake>();
		});
		TestTrue(TEXT("disabled state"), RecordSubsystem->GetOnlineState() == ESKKBOnlineState::Disabled);
		TestFalse(TEXT("not online"), RecordSubsystem->IsOnline());
		float RecordSkewSeconds = 1.f;
		TestFalse(TEXT("no clock skew"), RecordSubsystem->GetClockSkewSeconds(RecordSkewSeconds));
		const FString RecordStatus = RecordSubsystem->DescribeStatus();
		TestTrue(TEXT("status state"), RecordStatus.Contains(TEXT("online=Disabled")));
		TestTrue(TEXT("status skew"), RecordStatus.Contains(TEXT("skew=unknown")));
		RecordSubsystem->Deinitialize();
	});

	It("recovers Online after a failed submit so the next submit reaches the network", [this]()
	{
		StartClient(30);
		RecordClient->Submit(50, 3);
		if (!CheckRequests(1)) return;
		RecordNow = 15;
		RecordHttp->Complete(0, FRecordFake::Json(503, TEXT("{}")));
		TestTrue(TEXT("offline submit"), RecordClient->GetOnlineState() == ESKKBOnlineState::Offline);
		RecordClient->Submit(60, 4);
		CheckRequests(1);
		TickAt(15);
		if (!CheckRequests(2)) return;
		TestEqualSensitive(TEXT("probe"), RecordHttp->Requests[1].Request.Verb, TEXT("GET"));
		RecordHttp->Complete(1, RecordProbeJson(TEXT("")));
		TestTrue(TEXT("online again"), RecordClient->GetOnlineState() == ESKKBOnlineState::Online);
		RecordClient->Submit(70, 5);
		if (CheckRequests(3))
		{
			TestEqualSensitive(TEXT("submit on the network"), RecordHttp->Requests[2].Request.Verb, TEXT("POST"));
		}
	});
}

#endif
