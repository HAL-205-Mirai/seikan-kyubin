#pragma once

#include "CoreMinimal.h"

struct FSKKBHttpRequest
{
	FString Verb;
	FString Url;
	TMap<FString, FString> Headers;
	FString Body;
	float TimeoutS = 10.f;
};

struct FSKKBHttpResult
{
	bool bConnected = false;
	bool bTimedOut = false;
	int32 Status = 0;
	FString ContentType;
	FString Body;
	FString DateHeader;
};

class ISKKBRecordTransport
{
public:
	virtual ~ISKKBRecordTransport() = default;

	/** Returns a handle > 0. OnDone runs at most once, on the game thread, never inside Send,
	 *  never after Cancel(Handle), never after the transport is destroyed. */
	virtual int32 Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone) = 0;
	virtual void Cancel(int32 Handle) = 0;
};

class SEIKANKYUBIN_API FSKKBHttpRecordTransport final : public ISKKBRecordTransport
{
public:
	FSKKBHttpRecordTransport();
	virtual ~FSKKBHttpRecordTransport() override;
	FSKKBHttpRecordTransport(const FSKKBHttpRecordTransport&) = delete;
	FSKKBHttpRecordTransport& operator=(const FSKKBHttpRecordTransport&) = delete;

	virtual int32 Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone) override;
	virtual void Cancel(int32 Handle) override;

private:
	struct FState;
	TSharedRef<FState> RecordState;
};
