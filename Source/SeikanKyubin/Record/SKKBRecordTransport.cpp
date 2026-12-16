#include "Record/SKKBRecordTransport.h"

#include "Containers/Ticker.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"

struct FSKKBHttpRecordTransport::FState
{
	struct FRecordEntry
	{
		FHttpRequestPtr Request;
		TFunction<void(const FSKKBHttpResult&)> OnDone;
		bool bSending = true;
		bool bDeferred = false;
	};

	int32 LastHandle = 0;
	TMap<int32, FRecordEntry> Requests;

	void Deliver(int32 RecordHandle, const FSKKBHttpResult& RecordResult)
	{
		FRecordEntry RecordEntry;
		if (Requests.RemoveAndCopyValue(RecordHandle, RecordEntry))
		{
			RecordEntry.OnDone(RecordResult);
		}
	}
};

FSKKBHttpRecordTransport::FSKKBHttpRecordTransport()
	: RecordState(MakeShared<FState>())
{
}

FSKKBHttpRecordTransport::~FSKKBHttpRecordTransport()
{
	auto RecordPending = MoveTemp(RecordState->Requests);
	for (auto& RecordPair : RecordPending)
	{
		RecordPair.Value.Request->CancelRequest();
	}
}

int32 FSKKBHttpRecordTransport::Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone)
{
	check(IsInGameThread());
	const FHttpRequestRef RecordHttp = FHttpModule::Get().CreateRequest();
	RecordHttp->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
	RecordHttp->SetURL(Request.Url);
	RecordHttp->SetVerb(Request.Verb);
	RecordHttp->SetTimeout(Request.TimeoutS);
	for (const auto& RecordHeader : Request.Headers)
	{
		RecordHttp->SetHeader(RecordHeader.Key, RecordHeader.Value);
	}
	if (!Request.Body.IsEmpty())
	{
		RecordHttp->SetContentAsString(Request.Body);
	}

	do
	{
		RecordState->LastHandle = RecordState->LastHandle == MAX_int32 ? 1 : RecordState->LastHandle + 1;
	} while (RecordState->Requests.Contains(RecordState->LastHandle));
	const int32 RecordHandle = RecordState->LastHandle;
	const TWeakPtr<FState> RecordWeak = RecordState;
	RecordState->Requests.Add(RecordHandle, {RecordHttp, MoveTemp(OnDone)});

	const auto RecordComplete = [RecordWeak, RecordHandle](
		FHttpRequestPtr RecordRequest, FHttpResponsePtr RecordResponse, bool bRecordSuccess)
	{
		const auto RecordPinned = RecordWeak.Pin();
		auto* RecordEntry = RecordPinned ? RecordPinned->Requests.Find(RecordHandle) : nullptr;
		if (!RecordEntry || RecordEntry->bDeferred)
		{
			return;
		}

		FSKKBHttpResult RecordResult;
		RecordResult.bConnected = bRecordSuccess && RecordResponse.IsValid();
		RecordResult.bTimedOut = RecordRequest->GetFailureReason() == EHttpFailureReason::TimedOut;
		if (RecordResponse)
		{
			RecordResult.Status = RecordResponse->GetResponseCode();
			RecordResult.ContentType = RecordResponse->GetHeader(TEXT("Content-Type"));
			RecordResult.DateHeader = RecordResponse->GetHeader(TEXT("Date"));
			RecordResult.Body = RecordResponse->GetContentAsString();
		}
		if (!RecordEntry->bSending)
		{
			RecordPinned->Deliver(RecordHandle, RecordResult);
			return;
		}

		// PreCheck can complete inline. Keep the entry cancellable until the next tick.
		RecordEntry->bDeferred = true;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
			[RecordWeak, RecordHandle, RecordResult = MoveTemp(RecordResult)](float)
			{
				if (const auto RecordLive = RecordWeak.Pin())
				{
					RecordLive->Deliver(RecordHandle, RecordResult);
				}
				return false;
			}));
	};

	RecordHttp->OnProcessRequestComplete().BindLambda(RecordComplete);
	const bool bRecordStarted = RecordHttp->ProcessRequest();
	auto& RecordPending = RecordState->Requests.FindChecked(RecordHandle);
	if (!bRecordStarted && !RecordPending.bDeferred)
	{
		// Some backends fail without invoking the completion delegate.
		RecordComplete(RecordHttp, nullptr, false);
	}
	RecordPending.bSending = false;
	return RecordHandle;
}

void FSKKBHttpRecordTransport::Cancel(int32 Handle)
{
	check(IsInGameThread());
	FState::FRecordEntry RecordEntry;
	if (RecordState->Requests.RemoveAndCopyValue(Handle, RecordEntry))
	{
		RecordEntry.Request->CancelRequest();
	}
}
