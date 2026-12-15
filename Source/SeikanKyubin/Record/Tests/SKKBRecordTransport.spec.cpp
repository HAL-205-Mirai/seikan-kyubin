#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/Ticker.h"
#include "Record/SKKBRecordTransport.h"

BEGIN_DEFINE_SPEC(FSKKBRecordTransportSpec, "SKKB.Record.Transport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	enum class ERecordAction { Wait, Cancel, Destroy };

	void CheckFailure(ERecordAction RecordAction, const FDoneDelegate& RecordDone)
	{
		// Curl may resolve a bare hostname. An empty verb guarantees PreCheck fails before DNS.
		FSKKBHttpRequest RecordRequest;
		RecordRequest.Url = TEXT("not-a-url");
		// LogHttp (outside the LogSKKBRecord capture) logs both warnings once per request.
		AddExpectedErrorPlain(TEXT("ProcessRequest failed. No Verb was specified."), EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(TEXT("not-a-url completed with reason 'Other' after"), EAutomationExpectedErrorFlags::Contains, 1);

		TSharedPtr<FSKKBHttpRecordTransport> RecordTransport = MakeShared<FSKKBHttpRecordTransport>();
		const auto RecordCalls = MakeShared<int32>(0);
		const int32 RecordHandle = RecordTransport->Send(RecordRequest, [this, RecordCalls](const FSKKBHttpResult& RecordResult)
		{
			++*RecordCalls;
			TestTrue(TEXT("game thread"), IsInGameThread());
			TestFalse(TEXT("no connection"), RecordResult.bConnected);
		});
		TestTrue(TEXT("positive handle"), RecordHandle > 0);
		TestEqual(TEXT("not inline"), *RecordCalls, 0);
		if (RecordAction == ERecordAction::Cancel)
		{
			RecordTransport->Cancel(RecordHandle);
		}
		else if (RecordAction == ERecordAction::Destroy)
		{
			RecordTransport.Reset();
		}
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
			[this, RecordTransport, RecordCalls, RecordAction, RecordDone](float)
			{
				TestEqual(TEXT("deliveries"), *RecordCalls, RecordAction == ERecordAction::Wait ? 1 : 0);
				RecordDone.Execute();
				return false;
			}), 1.f);
	}
END_DEFINE_SPEC(FSKKBRecordTransportSpec)

void FSKKBRecordTransportSpec::Define()
{
	LatentIt("defers synchronous failure exactly once", FTimespan::FromSeconds(5), [this](const FDoneDelegate& RecordDone)
	{
		CheckFailure(ERecordAction::Wait, RecordDone);
	});
	LatentIt("suppresses deferred delivery after cancellation", FTimespan::FromSeconds(5), [this](const FDoneDelegate& RecordDone)
	{
		CheckFailure(ERecordAction::Cancel, RecordDone);
	});
	LatentIt("suppresses deferred delivery after destruction", FTimespan::FromSeconds(5), [this](const FDoneDelegate& RecordDone)
	{
		CheckFailure(ERecordAction::Destroy, RecordDone);
	});
}

#endif
