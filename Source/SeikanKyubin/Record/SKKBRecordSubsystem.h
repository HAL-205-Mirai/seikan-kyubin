#pragma once

#include "Containers/Ticker.h"
#include "Record/SKKBRecordClient.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SKKBRecordSubsystem.generated.h"

class USKKBRecordSettings;

struct FSKKBRecordStartup
{
	bool bEnabled = false;
	FString DisabledReason;
	FSKKBRecordClient::FConfig Config;
};

DECLARE_DYNAMIC_DELEGATE_TwoParams(FSKKBOnRankingsLoaded, bool, bSuccess, const TArray<FSKKBRankingEntry>&, Entries);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBOnPlayRecorded, const FSKKBPlayRecord&, Record);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBOnOnlineStateChanged, ESKKBOnlineState, State);

UCLASS()
class SEIKANKYUBIN_API USKKBRecordSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static FSKKBRecordStartup MakeStartup(bool bIsEditor, int32 EditorCVar, const FString& SecretsPath,
		const USKKBRecordSettings& Settings, const TCHAR* CommandLine);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

#if WITH_DEV_AUTOMATION_TESTS
	void StartForTest(const FSKKBRecordStartup& Startup, TFunction<TSharedRef<ISKKBRecordTransport>()> MakeTransport)
	{
		Start(Startup, MoveTemp(MakeTransport));
	}
#endif

	UFUNCTION(BlueprintCallable, Category="Record")
	void SubmitScore(int32 Score, int32 MaxCombo, int32 DurationS = 180);

	UFUNCTION(BlueprintCallable, Category="Record")
	void BeginPendingRecord();

	UFUNCTION(BlueprintCallable, Category="Record")
	void ClearLastPlayRecord();

	UFUNCTION(BlueprintCallable, Category="Record")
	void GetRankings(int32 Offset, int32 Count, FSKKBOnRankingsLoaded OnLoaded);

	UFUNCTION(BlueprintPure, Category="Record")
	FSKKBPlayRecord GetLastPlayRecord() const;

	UFUNCTION(BlueprintPure, Category="Record")
	bool IsPlayRecordPending() const;

	/** Disabled when the subsystem is disabled; otherwise the client's state. */
	UFUNCTION(BlueprintPure, Category="Record")
	ESKKBOnlineState GetOnlineState() const;

	/** True only while no write block is known. A successful POST or a rejected upload proves the write route;
	 *  a successful probe clears the block only when no uploadable play is waiting to try one. */
	UFUNCTION(BlueprintPure, Category="Record")
	bool IsOnline() const;

	/** Coded plays waiting for confirmation, including an upload in flight and a play skipped for this run. */
	UFUNCTION(BlueprintPure, Category="Record")
	int32 GetQueuedCount() const;

	void Flush();
	void SetForceOffline(bool bRecordForce);

	/** This machine's UTC minus the server's, in seconds, from the last successful probe.
	 *  Returns false until a Date header has been parsed. */
	UFUNCTION(BlueprintCallable, BlueprintPure=false, Category="Record")
	bool GetClockSkewSeconds(float& OutSeconds) const;

	UPROPERTY(BlueprintAssignable, Category="Record")
	FSKKBOnPlayRecorded OnPlayRecorded;

	UPROPERTY(BlueprintAssignable, Category="Record")
	FSKKBOnOnlineStateChanged OnOnlineStateChanged;

	void GetRankingsNative(int32 Offset, int32 Count, TFunction<void(bool, const TArray<FSKKBRankingEntry>&)> OnDone);
	FString DescribeStatus() const;
	bool IsEnabled() const { return Client.IsValid(); }

private:
	void Start(const FSKKBRecordStartup& Startup, TFunction<TSharedRef<ISKKBRecordTransport>()> MakeTransport);

	FTSTicker::FDelegateHandle RecordTicker;
	TSharedPtr<ISKKBRecordTransport> Transport;
	TUniquePtr<FSKKBRecordClient> Client;
	FSKKBRecordEndpoint Endpoint;
	FString RecordQueueDir;
	TCHAR RecordMachinePrefix = TEXT('?');
	FString DisabledReason;
	FSKKBPlayRecord DisabledRecord;
};
