#pragma once

#include "Record/SKKBRecordTransport.h"

#if WITH_DEV_AUTOMATION_TESTS

class FSKKBRecordFakeTransport final : public ISKKBRecordTransport
{
public:
	struct FRecordRequest
	{
		FSKKBHttpRequest Request;
		int32 Handle;
		bool bCancelled;
		TFunction<void(const FSKKBHttpResult&)> OnDone;
	};

	TArray<FRecordRequest> Requests;
	TArray<int32> CancelledHandles;
	TFunction<void(const FSKKBHttpRequest&)> OnSend;

	virtual int32 Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone) override
	{
		if (OnSend)
		{
			OnSend(Request);
		}
		const int32 RecordHandle = Requests.Num() + 1;
		Requests.Add({Request, RecordHandle, false, MoveTemp(OnDone)});
		return RecordHandle;
	}

	virtual void Cancel(int32 Handle) override
	{
		if (Requests.IsValidIndex(Handle - 1))
		{
			Requests[Handle - 1].bCancelled = true;
			CancelledHandles.Add(Handle);
		}
	}

	void Complete(int32 Index, const FSKKBHttpResult& Result)
	{
		if (!Requests.IsValidIndex(Index))
		{
			return;
		}
		if (!Requests[Index].bCancelled)
		{
			ForceComplete(Index, Result);
		}
	}

	/** Deliberately allow late and duplicate callbacks. The callback itself can grow Requests. */
	void ForceComplete(int32 Index, const FSKKBHttpResult& Result)
	{
		if (!Requests.IsValidIndex(Index))
		{
			return;
		}
		auto RecordCallback = Requests[Index].OnDone;
		RecordCallback(Result);
	}

	static FSKKBHttpResult Json(int32 Status, const FString& Body)
	{
		return {true, false, Status, TEXT("application/json"), Body, {}};
	}

	static FSKKBHttpResult Html(int32 Status)
	{
		return {true, false, Status, TEXT("text/html"), TEXT("<html>Login</html>"), {}};
	}

	static FSKKBHttpResult NoConnection() { return {}; }

	static FSKKBHttpResult TimedOut()
	{
		FSKKBHttpResult RecordResult;
		RecordResult.bTimedOut = true;
		return RecordResult;
	}
};

#endif
