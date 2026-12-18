#pragma once

#include "Math/RandomStream.h"
#include "Record/SKKBRecordQueue.h"
#include "Record/SKKBRecordTransport.h"
#include "Record/SKKBRecordTypes.h"

/** Game-thread record API. The active submission can outlive its result screen. */
class SEIKANKYUBIN_API FSKKBRecordClient
{
public:
	struct FConfig
	{
		FSKKBRecordEndpoint Endpoint;
		FSKKBRecordSecrets Secrets;
		float SubmitAttemptTimeoutS = 10.f;
		int32 SubmitRetries = 2;
		float SubmitRetryDelayS = 1.f;
		float SubmitDeadlineS = 15.f;
		float ProbeIntervalS = 30.f;
		float ProbeTimeoutS = 5.f;
		TCHAR MachinePrefix = TEXT('X');
		FString QueueRoot; // Empty disables persistence, venue codes and uploads.
		int32 VenueCodeMaxTries = 1000;
	};

	/** Empty members use FPlatformTime::Seconds and FDateTime::UtcNow respectively. */
	struct FClock
	{
		TFunction<double()> NowSeconds;
		TFunction<FDateTime()> UtcNow;
	};

	FSKKBRecordClient(const FConfig& Config, TSharedRef<ISKKBRecordTransport> Transport, FClock Clock = {},
		FSKKBRecordFileOps FileOps = {});
	~FSKKBRecordClient();
	FSKKBRecordClient(const FSKKBRecordClient&) = delete;
	FSKKBRecordClient& operator=(const FSKKBRecordClient&) = delete;

	void Tick();
	void Submit(int32 Score, int32 MaxCombo, int32 DurationS = FSKKBPlayData::DefaultDurationS);
	void BeginPending();
	void ClearLastRecord();
	const FSKKBPlayRecord& GetLastRecord() const { return LastRecord; }
	bool IsPending() const { return LastRecord.Status == ESKKBPlayRecordStatus::Pending; }
	ESKKBOnlineState GetOnlineState() const { return OnlineState; }
	/** Local UTC minus the server's last Date header, in seconds. Empty until a probe parses one. */
	TOptional<double> GetClockSkewSeconds() const { return ClockSkew; }
	void SetForceOffline(bool bForce);
	void Flush();
	int32 GetQueuedCount() const;
	bool IsForceOffline() const { return bForceOffline; }
	void GetRankings(int32 Offset, int32 Count, TFunction<void(bool, const TArray<FSKKBRankingEntry>&)> OnDone);

#if WITH_DEV_AUTOMATION_TESTS
	/** Restarts the venue-code draw sequence, so a test can force a repeat deterministically. */
	void SetRandomSeedForTest(int32 Seed) { RecordRandom.Initialize(Seed); }
#endif

	TFunction<void(const FSKKBPlayRecord&)> OnRecorded;
	TFunction<void(ESKKBOnlineState)> OnStateChanged;

private:
	struct FRecordSubmit
	{
		FSKKBPlayData Play;
		uint64 Generation = 0;
		double Deadline = 0;
		double RetryAt = 0;
		int32 Retries = 0;
		int32 Handle = 0; // Zero while waiting for a retry.
	};

	struct FRecordCallback
	{
		int32 Handle = 0;
		TFunction<void(const FSKKBHttpResult&)> OnDone;
	};

	FSKKBHttpRequest MakeRequest(const TCHAR* Verb, const FString& Path, float TimeoutS) const;
	int32 Send(const FSKKBHttpRequest& Request, TFunction<void(const FSKKBHttpResult&)> OnDone);
	void Cancel(int32 Handle);
	int32 PostScore(const FSKKBPlayData& RecordPlay, float RecordTimeout, TFunction<void(const FSKKBHttpResult&)> RecordDone);
	void SendSubmit(double Now);
	void OnSubmitResult(const FSKKBHttpResult& Result);
	void TickProbe(double Now);
	void SendProbe(double Now);
	void OnProbeResult(const FSKKBHttpResult& Result);
	void RecordProbeSkew(double Skew);
	FRecordSubmit TakeSubmit();
	void FallBack(TOptional<ESKKBOnlineState> NewState = {});
	bool IssueCode(FSKKBPlayData& RecordPlay);
	void FinishSuccess(FSKKBPlayData& RecordPlay, const FString& RecordCode);
	void DropRejected(const FSKKBPlayData& RecordPlay, const FString& RecordError);
	bool IsUploadable(const FSKKBPlayData& RecordPlay) const;
	int32 GetUploadableCount() const;
	void TryStartUpload(bool bTrialOnly);
	void OnUploadResult(const FString& RecordRequestId, const FSKKBHttpResult& RecordResult);
	void CancelUpload();
	void Publish(const FRecordSubmit& Submission, FSKKBPlayRecord Record);
	void SetOnlineState(ESKKBOnlineState State);
	void LogConfigError(const TCHAR* Operation, const FSKKBHttpResult& Result);
	FString SafeLogText(FString Text) const;

	FConfig Config;
	TSharedRef<ISKKBRecordTransport> Transport;
	FClock Clock;
	TMap<int32, TSharedPtr<FRecordCallback>> InFlight;
	TOptional<FRecordSubmit> ActiveSubmit;
	// ActiveSubmit owns the live submitting play. This list holds recovered and fallen-back plays.
	TUniquePtr<FSKKBRecordQueue> RecordQueue;
	TArray<FSKKBPlayData> RecordPending;
	bool bRecordHistoryReady = false;
	TSet<FString> RecordIssued;
	// Codes whose history append failed; FinishSuccess retries the append before the play's last copy is retired.
	TSet<FString> RecordUnappendedCodes;
	// Uploads whose valid 2xx returned a different code. They stay on disk and are retried on the next launch.
	TSet<FString> RecordSkippedUploads;
	FRandomStream RecordRandom;
	int32 RecordUploadHandle = 0;
	uint64 DisplayGeneration = 0;
	FSKKBPlayRecord LastRecord;
	ESKKBOnlineState OnlineState = ESKKBOnlineState::Unknown;
	bool bForceOffline = false;
	bool bWriteBlocked = false;
	bool bLoggedConfigError = false;
	TOptional<double> ClockSkew;
	TOptional<double> LastProbeSentAt; // Empty means the next tick probes immediately.
	TOptional<double> LastClockWarningSkew;
	int32 ProbeHandle = 0; // Zero while no probe is in flight.
};
